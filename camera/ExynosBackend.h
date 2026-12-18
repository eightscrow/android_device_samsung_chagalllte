// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>

#include "IBackend.h"
#include "SensorProfile.h"

namespace chagall {

// Serialize backend calls. Open before starting the worker and close after joining it.
class ExynosBackend final : public IBackend {
public:
    ExynosBackend();
    ~ExynosBackend() override;

    ExynosBackend(const ExynosBackend&) = delete;
    ExynosBackend& operator=(const ExynosBackend&) = delete;

    int open(int cameraId, BackendCallbacks callbacks) override;
    int configurePreview(uint32_t width, uint32_t height,
                         int32_t minFps, int32_t maxFps) override;
    int applyControls(const BackendControls& controls) override;
    int startPreview() override;
    void stopPreview() override;
    bool isPreviewRunning() override;
    int takePicture() override;
    void cancelPicture() override;
    int autoFocus() override;
    void cancelAutoFocus() override;
    void close() override;

private:
    struct Impl;
    Impl* impl_ = nullptr;
};

}  // namespace chagall
