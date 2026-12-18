// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <hardware/camera3.h>
#include <hardware/camera_common.h>

#include <atomic>
#include <functional>
#include <mutex>
#include <vector>

#include "BufferMapper.h"
#include "ExynosBackend.h"
#include "Hal3Engine.h"

namespace chagall {

class Camera3Device {
public:
    Camera3Device(int cameraId, const hw_module_t* module, std::function<void()> onClosed);
    ~Camera3Device();

    Camera3Device(const Camera3Device&) = delete;
    Camera3Device& operator=(const Camera3Device&) = delete;

    int open();
    camera3_device_t* device() { return &dev_; }

private:
    int initialize(const camera3_callback_ops_t* callbackOps);
    int configureStreams(camera3_stream_configuration_t* streamList);
    const camera_metadata_t* constructDefaultRequestSettings(int type);
    int processCaptureRequest(camera3_capture_request_t* request);
    void dump(int fd);
    int flush();
    int closeDevice();

    void handleShutter(uint32_t frameNumber, int64_t timestampNs);
    void handleError(uint32_t frameNumber, void* errorStream, int errorCode);
    void handleResult(const EngineResult& result);

    static int sInitialize(const camera3_device_t* dev, const camera3_callback_ops_t* ops);
    static int sConfigureStreams(const camera3_device_t* dev,
                                 camera3_stream_configuration_t* list);
    static const camera_metadata_t* sConstructDefaultRequestSettings(
        const camera3_device_t* dev, int type);
    static int sProcessCaptureRequest(const camera3_device_t* dev,
                                      camera3_capture_request_t* request);
    static void sDump(const camera3_device_t* dev, int fd);
    static int sFlush(const camera3_device_t* dev);
    static int sClose(hw_device_t* device);

    static Camera3Device* from(const camera3_device_t* dev) {
        return static_cast<Camera3Device*>(dev->priv);
    }

    const int cameraId_;
    const SensorProfile* const profile_;
    std::function<void()> onClosed_;

    camera3_device_t dev_{};
    camera3_device_ops_t ops_{};
    const camera3_callback_ops_t* callbackOps_ = nullptr;

    ExynosBackend backend_;
    BufferMapper mapper_;
    Hal3Engine engine_;

    std::mutex metaMu_;
    std::vector<EngineStream> configuredStreams_;
    BackendControls lastControls_{};
    bool hasSettingsSinceConfigure_ = false;
    camera_metadata_t* templates_[CAMERA3_TEMPLATE_COUNT]{};
    std::atomic<bool> closedOnce_{false};
};

}  // namespace chagall
