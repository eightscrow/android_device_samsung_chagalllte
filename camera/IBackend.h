// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

namespace chagall {

struct BackendControls {
    uint8_t captureIntent = 1;  // PREVIEW
    int32_t aeExposureComp = 0;
    int32_t minFps = 15;
    int32_t maxFps = 30;
    uint8_t awbMode = 1;       // AUTO
    uint8_t antibanding = 3;   // AUTO
    uint8_t afMode = 4;        // CONTINUOUS_PICTURE
    uint8_t flashMode = 0;     // OFF
    uint8_t jpegQuality = 95;
    uint8_t thumbQuality = 85;
    int32_t jpegOrientation = 0;
    uint32_t pictureWidth = 0;
    uint32_t pictureHeight = 0;
    uint32_t thumbWidth = 320;
    uint32_t thumbHeight = 240;
    int32_t zoomIndex = 0;     // 0..30 (1.0x..4.0x in 0.1x steps)
    bool hasGps = false;
    double gpsLat = 0.0;
    double gpsLon = 0.0;
    double gpsAlt = 0.0;
    int64_t gpsTime = 0;

    bool operator==(const BackendControls& o) const {
        return aeExposureComp == o.aeExposureComp &&
               minFps == o.minFps && maxFps == o.maxFps &&
               awbMode == o.awbMode && antibanding == o.antibanding &&
               afMode == o.afMode && flashMode == o.flashMode &&
               jpegQuality == o.jpegQuality && thumbQuality == o.thumbQuality &&
               jpegOrientation == o.jpegOrientation &&
               pictureWidth == o.pictureWidth && pictureHeight == o.pictureHeight &&
               thumbWidth == o.thumbWidth && thumbHeight == o.thumbHeight &&
               zoomIndex == o.zoomIndex && hasGps == o.hasGps &&
               (!hasGps || (gpsLat == o.gpsLat && gpsLon == o.gpsLon &&
                            gpsAlt == o.gpsAlt && gpsTime == o.gpsTime));
    }
    bool operator!=(const BackendControls& o) const { return !(*this == o); }
};

// Copy borrowed bytes before returning. Do not reenter the backend.
struct BackendCallbacks {
    std::function<void(const uint8_t* data, size_t bytes, uint32_t width, uint32_t height,
                       int64_t timestampNs)>
        onPreviewFrame;
    std::function<void(int64_t timestampNs)> onShutter;
    std::function<void(const uint8_t* data, size_t bytes)> onJpeg;
    std::function<void(bool focused)> onAutoFocus;
    std::function<void(int32_t errorCode)> onError;
};

class IBackend {
public:
    virtual ~IBackend() = default;
    virtual int open(int cameraId, BackendCallbacks callbacks) = 0;
    virtual int configurePreview(uint32_t width, uint32_t height,
                                 int32_t minFps, int32_t maxFps) = 0;
    virtual int applyControls(const BackendControls& controls) = 0;
    virtual int startPreview() = 0;
    virtual void stopPreview() = 0;
    virtual bool isPreviewRunning() { return false; }
    virtual int takePicture() = 0;
    virtual void cancelPicture() = 0;
    virtual int autoFocus() = 0;
    virtual void cancelAutoFocus() = 0;
    virtual void close() = 0;
};

class IBufferWriter {
public:
    virtual ~IBufferWriter() = default;
    virtual bool writeYuv(const void* handle, uint32_t streamW, uint32_t streamH, int streamFmt,
                          const uint8_t* srcNv21, size_t srcBytes,
                          uint32_t srcW, uint32_t srcH) = 0;
    virtual bool writeBlob(const void* handle, const uint8_t* jpeg, size_t jpegLen) = 0;
};

}  // namespace chagall
