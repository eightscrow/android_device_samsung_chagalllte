// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#include "Camera3Device.h"

#include <android/log.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <exynos_format.h>
#include <hardware/gralloc.h>
#include <system/graphics.h>

#include "Metadata.h"

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "ChagallCameraHAL", __VA_ARGS__)

static_assert(sizeof(((camera3_stream_t*)nullptr)->usage) == sizeof(uint32_t));
static_assert(sizeof(camera3_jpeg_blob_t) == 8);
static_assert(offsetof(camera3_jpeg_blob_t, jpeg_size) == 4);
static_assert(CAMERA3_JPEG_BLOB_ID == 0xff);

namespace chagall {

Camera3Device::Camera3Device(int cameraId, const hw_module_t* module,
                             std::function<void()> onClosed)
    : cameraId_(cameraId),
      profile_(getSensorProfile(cameraId)),
      onClosed_(std::move(onClosed)),
      engine_(cameraId, &backend_, &mapper_) {
    memset(&dev_, 0, sizeof(dev_));
    memset(&ops_, 0, sizeof(ops_));

    ops_.initialize = sInitialize;
    ops_.configure_streams = sConfigureStreams;
    ops_.construct_default_request_settings = sConstructDefaultRequestSettings;
    ops_.process_capture_request = sProcessCaptureRequest;
    ops_.dump = sDump;
    ops_.flush = sFlush;

    dev_.common.tag = HARDWARE_DEVICE_TAG;
    dev_.common.version = CAMERA_DEVICE_API_VERSION_3_3;
    dev_.common.module = const_cast<hw_module_t*>(module);
    dev_.common.close = sClose;
    dev_.ops = &ops_;
    dev_.priv = this;
}

Camera3Device::~Camera3Device() {
    engine_.close();
    for (int i = 0; i < CAMERA3_TEMPLATE_COUNT; ++i) {
        if (templates_[i]) {
            free_camera_metadata(templates_[i]);
            templates_[i] = nullptr;
        }
    }
}

int Camera3Device::open() {
    if (!profile_) return -EINVAL;
    if (!mapper_.init()) return -ENODEV;
    return engine_.open();
}

int Camera3Device::initialize(const camera3_callback_ops_t* callbackOps) {
    if (!callbackOps || !callbackOps->process_capture_result || !callbackOps->notify) {
        return -EINVAL;
    }

    std::lock_guard<std::mutex> lock(metaMu_);
    if (callbackOps_ != nullptr) return -EINVAL;

    EngineCallbacks cb;
    cb.onShutter = [this](uint32_t frame, int64_t tsNs) { handleShutter(frame, tsNs); };
    cb.onError = [this](uint32_t frame, void* stream, int code) {
        handleError(frame, stream, code);
    };
    cb.onResult = [this](const EngineResult& res) { handleResult(res); };

    callbackOps_ = callbackOps;
    const int rc = engine_.initialize(std::move(cb));
    if (rc != 0) {
        callbackOps_ = nullptr;
    }
    return rc;
}

int Camera3Device::configureStreams(camera3_stream_configuration_t* streamList) {
    if (!streamList || !streamList->streams || streamList->num_streams == 0) {
        return -EINVAL;
    }
    if (streamList->operation_mode != CAMERA3_STREAM_CONFIGURATION_NORMAL_MODE) {
        return -EINVAL;
    }
    if (streamList->num_streams > kMaxOutputStreams) {
        return -EINVAL;
    }

    const size_t n = streamList->num_streams;
    std::vector<StreamSpec> specs(n);
    std::vector<void*> fwStreams(n);
    for (size_t i = 0; i < n; ++i) {
        camera3_stream_t* s = streamList->streams[i];
        if (!s) return -EINVAL;
        specs[i] = StreamSpec{
            s->stream_type,
            s->width,
            s->height,
            s->format,
            s->rotation,
            s->usage,
            static_cast<int32_t>(s->data_space),
        };
        fwStreams[i] = s;
    }

    std::vector<EngineStream> committed;
    const int rc = engine_.configureStreams(specs.data(), fwStreams.data(), n, committed);
    if (rc != 0) {
        return rc;
    }

    // SW_READ_OFTEN selects cached ION on this allocator.
    constexpr uint32_t kProducerUsage = GRALLOC_USAGE_SW_WRITE_OFTEN |
                                        GRALLOC_USAGE_SW_READ_OFTEN |
                                        GRALLOC_USAGE_HW_CAMERA_WRITE;
    for (size_t i = 0; i < n; ++i) {
        camera3_stream_t* s = streamList->streams[i];
        s->usage = kProducerUsage;
        s->max_buffers = committed[i].maxBuffers;
        s->priv = reinterpret_cast<void*>(static_cast<uintptr_t>(committed[i].id));
        if (s->format == HAL_PIXEL_FORMAT_IMPLEMENTATION_DEFINED) {
            s->format = committed[i].format;
        }
    }

    {
        std::lock_guard<std::mutex> lock(metaMu_);
        configuredStreams_ = std::move(committed);
        hasSettingsSinceConfigure_ = false;
        lastControls_ = BackendControls{};
    }

    return 0;
}

const camera_metadata_t* Camera3Device::constructDefaultRequestSettings(int type) {
    if (engine_.isFatal() || engine_.isClosed()) return nullptr;
    if (type <= 0 || type >= CAMERA3_TEMPLATE_COUNT) return nullptr;
    std::lock_guard<std::mutex> lock(metaMu_);
    if (!templates_[type]) {
        templates_[type] = buildRequestTemplate(cameraId_, type);
    }
    return templates_[type];
}

int Camera3Device::processCaptureRequest(camera3_capture_request_t* request) {
    if (!request || !request->output_buffers || request->num_output_buffers == 0 ||
        request->num_output_buffers > kMaxOutputStreams || request->input_buffer != nullptr) {
        return -EINVAL;
    }

    Hal3Engine::AdmissionScope admission(engine_);

    EngineRequest engReq;
    engReq.frameNumber = request->frame_number;
    BackendControls candidateControls{};
    bool candidateHasSettings = false;

    {
        std::lock_guard<std::mutex> lock(metaMu_);
        if (configuredStreams_.empty()) return -EINVAL;

        if (request->settings == nullptr && !hasSettingsSinceConfigure_) {
            LOGE("cam%d first request after configure has null settings", cameraId_);
            return -EINVAL;
        }

        if (!parseRequestControls(*profile_, request->settings, lastControls_,
                                  candidateControls, engReq.afTrigger,
                                  engReq.aePrecaptureTrigger)) {
            return -EINVAL;
        }
        engReq.controls = candidateControls;
        candidateHasSettings = hasSettingsSinceConfigure_ || (request->settings != nullptr);

        engReq.buffers.reserve(request->num_output_buffers);
        for (uint32_t i = 0; i < request->num_output_buffers; ++i) {
            const camera3_stream_buffer_t& sb = request->output_buffers[i];
            if (!sb.stream || !sb.buffer || !(*sb.buffer) ||
                sb.status != CAMERA3_BUFFER_STATUS_OK) {
                return -EINVAL;
            }

            const EngineStream* found = nullptr;
            for (const auto& cs : configuredStreams_) {
                if (cs.frameworkStream == sb.stream) {
                    found = &cs;
                    break;
                }
            }
            if (!found) return -EINVAL;
            const auto streamId = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(sb.stream->priv));
            if (streamId != found->id) return -EINVAL;

            EngineBufferReq br;
            br.streamId = found->id;
            br.frameworkStream = found->frameworkStream;
            br.bufferHandle = *sb.buffer;
            br.width = found->width;
            br.height = found->height;
            br.format = found->format;
            br.isBlob = found->isBlob;
            br.acquireFence = sb.acquire_fence;
            engReq.buffers.push_back(br);
        }
    }

    const int rc = engine_.submitRequest(std::move(engReq), /*alreadyEntered*/ true);
    if (rc == 0) {
        std::lock_guard<std::mutex> lock(metaMu_);
        lastControls_ = candidateControls;
        hasSettingsSinceConfigure_ = candidateHasSettings;
    }
    return rc;
}

void Camera3Device::dump(int fd) {
    if (fd < 0) return;
    dprintf(fd, "ChagallCameraHAL cam%d: completed=%llu errors=%llu fatal=%d\n",
            cameraId_,
            static_cast<unsigned long long>(engine_.completedFrames()),
            static_cast<unsigned long long>(engine_.errorFrames()),
            engine_.isFatal() ? 1 : 0);
}

int Camera3Device::flush() {
    return engine_.flush();
}

int Camera3Device::closeDevice() {
    if (closedOnce_.exchange(true, std::memory_order_acq_rel)) {
        return 0;
    }
    engine_.close();
    auto cb = std::move(onClosed_);
    delete this;
    if (cb) cb();
    return 0;
}

void Camera3Device::handleShutter(uint32_t frameNumber, int64_t timestampNs) {
    camera3_notify_msg_t msg{};
    msg.type = CAMERA3_MSG_SHUTTER;
    msg.message.shutter.frame_number = frameNumber;
    msg.message.shutter.timestamp = static_cast<uint64_t>(timestampNs);
    callbackOps_->notify(callbackOps_, &msg);
}

void Camera3Device::handleError(uint32_t frameNumber, void* errorStream, int errorCode) {
    camera3_notify_msg_t msg{};
    msg.type = CAMERA3_MSG_ERROR;
    msg.message.error.frame_number = frameNumber;
    msg.message.error.error_stream = static_cast<camera3_stream_t*>(errorStream);
    msg.message.error.error_code = errorCode;
    callbackOps_->notify(callbackOps_, &msg);
}

void Camera3Device::handleResult(const EngineResult& res) {
    camera_metadata_t* meta = nullptr;
    if (res.hasMetadata) {
        meta = buildResultMetadata(*profile_, res);
        if (!meta) {
            handleError(res.frameNumber, nullptr, CAMERA3_MSG_ERROR_RESULT);
        }
    }

    std::vector<buffer_handle_t> handleStorage(res.buffers.size());
    std::vector<camera3_stream_buffer_t> outBufs(res.buffers.size());
    for (size_t i = 0; i < res.buffers.size(); ++i) {
        handleStorage[i] = static_cast<buffer_handle_t>(res.buffers[i].bufferHandle);
        outBufs[i].stream = static_cast<camera3_stream_t*>(res.buffers[i].frameworkStream);
        outBufs[i].buffer = &handleStorage[i];
        outBufs[i].status = res.buffers[i].ok ? CAMERA3_BUFFER_STATUS_OK
                                              : CAMERA3_BUFFER_STATUS_ERROR;
        outBufs[i].acquire_fence = -1;
        outBufs[i].release_fence = res.buffers[i].releaseFence;
    }

    camera3_capture_result_t halRes{};
    halRes.frame_number = res.frameNumber;
    halRes.result = meta;
    halRes.num_output_buffers = static_cast<uint32_t>(outBufs.size());
    halRes.output_buffers = outBufs.empty() ? nullptr : outBufs.data();
    halRes.input_buffer = nullptr;
    halRes.partial_result = meta ? 1 : 0;

    callbackOps_->process_capture_result(callbackOps_, &halRes);

    if (meta) {
        free_camera_metadata(meta);
    }
}

int Camera3Device::sInitialize(const camera3_device_t* dev, const camera3_callback_ops_t* ops) {
    return dev ? from(dev)->initialize(ops) : -EINVAL;
}

int Camera3Device::sConfigureStreams(const camera3_device_t* dev,
                                     camera3_stream_configuration_t* list) {
    return dev ? from(dev)->configureStreams(list) : -EINVAL;
}

const camera_metadata_t* Camera3Device::sConstructDefaultRequestSettings(
    const camera3_device_t* dev, int type) {
    return dev ? from(dev)->constructDefaultRequestSettings(type) : nullptr;
}

int Camera3Device::sProcessCaptureRequest(const camera3_device_t* dev,
                                          camera3_capture_request_t* request) {
    return dev ? from(dev)->processCaptureRequest(request) : -EINVAL;
}

void Camera3Device::sDump(const camera3_device_t* dev, int fd) {
    if (dev) from(dev)->dump(fd);
}

int Camera3Device::sFlush(const camera3_device_t* dev) {
    return dev ? from(dev)->flush() : -EINVAL;
}

int Camera3Device::sClose(hw_device_t* device) {
    if (!device) return -EINVAL;
    auto* camDev = reinterpret_cast<camera3_device_t*>(device);
    return from(camDev)->closeDevice();
}

}  // namespace chagall
