// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#include <android/log.h>
#include <cerrno>
#include <cstddef>
#include <hardware/camera3.h>
#include <hardware/camera_common.h>

#include <atomic>
#include <mutex>
#include <new>

#include "Camera3Device.h"
#include "Metadata.h"
#include "SensorProfile.h"

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "ChagallCameraHAL", __VA_ARGS__)

static_assert(offsetof(camera_module_t, set_torch_mode_strength) >
              offsetof(camera_module_t, notify_device_state_change));

namespace {

std::mutex gModuleMu;
const camera_module_callbacks_t* gModuleCallbacks = nullptr;
camera_metadata_t* gStaticMeta[chagall::kCameraCount]{};
std::atomic<int> gOpenCameraId{-1};

const char* const kConflictForCam0[] = {"1"};
const char* const kConflictForCam1[] = {"0"};

int getNumberOfCameras() {
    return chagall::kCameraCount;
}

int getCameraInfo(int cameraId, struct camera_info* info) {
    if (!info) return -EINVAL;
    const chagall::SensorProfile* p = chagall::getSensorProfile(cameraId);
    if (!p) return -EINVAL;

    std::lock_guard<std::mutex> lock(gModuleMu);
    if (!gStaticMeta[cameraId]) {
        gStaticMeta[cameraId] = chagall::buildStaticMetadata(cameraId);
        if (!gStaticMeta[cameraId]) return -ENOMEM;
    }

    info->facing = p->isFront ? CAMERA_FACING_FRONT : CAMERA_FACING_BACK;
    info->orientation = p->orientation;
    info->device_version = CAMERA_DEVICE_API_VERSION_3_3;
    info->static_camera_characteristics = gStaticMeta[cameraId];
    info->resource_cost = 100;
    info->conflicting_devices = const_cast<char**>(cameraId == 0 ? kConflictForCam0
                                                                 : kConflictForCam1);
    info->conflicting_devices_length = 1;
    return 0;
}

int setCallbacks(const camera_module_callbacks_t* callbacks) {
    std::lock_guard<std::mutex> lock(gModuleMu);
    gModuleCallbacks = callbacks;
    return 0;
}

int setTorchMode(const char* cameraId, bool /*enabled*/) {
    if (chagall::parseCameraId(cameraId) < 0) return -EINVAL;
    return -ENOSYS;
}

int moduleInit() {
    return 0;
}

int moduleOpen(const struct hw_module_t* module, const char* id, struct hw_device_t** device) {
    if (!module || !device) return -EINVAL;
    *device = nullptr;

    const int cameraId = chagall::parseCameraId(id);
    if (cameraId < 0) {
        LOGE("moduleOpen: invalid camera id '%s'", id ? id : "(null)");
        return -EINVAL;
    }

    // Reserve the single Exynos5420 ISP for one sensor at a time.
    int expected = -1;
    if (!gOpenCameraId.compare_exchange_strong(expected, cameraId, std::memory_order_acq_rel)) {
        LOGE("moduleOpen: cam%d already open while opening cam%d", expected, cameraId);
        return (expected == cameraId) ? -EBUSY : -EUSERS;
    }

    auto* dev = new (std::nothrow) chagall::Camera3Device(cameraId, module, [] {
        gOpenCameraId.store(-1, std::memory_order_release);
    });
    if (!dev) {
        gOpenCameraId.store(-1, std::memory_order_release);
        return -ENOMEM;
    }

    const int rc = dev->open();
    if (rc != 0) {
        delete dev;
        gOpenCameraId.store(-1, std::memory_order_release);
        return rc;
    }

    *device = &dev->device()->common;
    return 0;
}

struct hw_module_methods_t gModuleMethods = {
    moduleOpen,
};

}  // namespace

extern "C" {
camera_module_t HAL_MODULE_INFO_SYM = {
    {
        HARDWARE_MODULE_TAG,
        CAMERA_MODULE_API_VERSION_2_4,
        HARDWARE_HAL_API_VERSION,
        CAMERA_HARDWARE_MODULE_ID,
        "Chagall Exynos5420 HAL3 Camera",
        "eightscrow",
        &gModuleMethods,
        nullptr,
        {0},
    },
    getNumberOfCameras,
    getCameraInfo,
    setCallbacks,
    nullptr,   // get_vendor_tag_ops
    nullptr,   // open_legacy
    setTorchMode,
    moduleInit,
    nullptr,   // get_physical_camera_info
    nullptr,   // is_stream_combination_supported
    nullptr,   // notify_device_state_change
    nullptr,   // set_torch_mode_strength
    {nullptr, nullptr},
};
}
