// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <vector>

namespace chagall {

struct Size2D {
    uint32_t width;
    uint32_t height;
};

struct FpsRange {
    int32_t minFps;
    int32_t maxFps;
};

constexpr int kFmtYCrCb420Sp = 0x11;     // HAL_PIXEL_FORMAT_YCrCb_420_SP
constexpr int kFmtBlob = 0x21;           // HAL_PIXEL_FORMAT_BLOB
constexpr int kFmtImplDefined = 0x22;    // HAL_PIXEL_FORMAT_IMPLEMENTATION_DEFINED
constexpr int kFmtYCbCr420_888 = 0x23;   // HAL_PIXEL_FORMAT_YCbCr_420_888
constexpr int kFmtExynosNv21M = 0x117;   // HAL_PIXEL_FORMAT_EXYNOS_YCrCb_420_SP_M

constexpr uint32_t kUsageProtected = 0x00004000u;     // GRALLOC_USAGE_PROTECTED
constexpr uint32_t kUsageVideoEncoder = 0x00010000u;  // GRALLOC_USAGE_HW_VIDEO_ENCODER
constexpr int32_t kDataspaceUnknown = 0;              // HAL_DATASPACE_UNKNOWN
constexpr int32_t kDataspaceJfifLegacy = 0x00000101;  // HAL_DATASPACE_JFIF
constexpr int32_t kDataspaceV0Jfif = 0x08c20000;      // HAL_DATASPACE_V0_JFIF

constexpr int kCameraCount = 2;
constexpr uint32_t kMaxPreviewBuffers = 4;
constexpr uint32_t kMaxBlobBuffers = 2;
constexpr uint32_t kMaxOutputStreams = 3;  // Up to 2 YUV/preview + 1 BLOB

struct SensorProfile {
    int id;
    bool isFront;
    int32_t orientation;
    Size2D activeArray;
    float physicalWidthMm;
    float physicalHeightMm;
    float focalLengthMm;
    float aperture;
    float maxDigitalZoom;
    bool hasFlash;
    bool hasAutoFocus;
    float minFocusDistance;
    int32_t aeCompMin;
    int32_t aeCompMax;
    int32_t aeCompStepNum;
    int32_t aeCompStepDen;
    uint32_t maxJpegBytes;
    const Size2D* previewSizes;
    size_t previewSizeCount;
    const Size2D* jpegSizes;
    size_t jpegSizeCount;
    const Size2D* thumbSizes;
    size_t thumbSizeCount;
    const FpsRange* fpsRanges;
    size_t fpsRangeCount;
};

namespace detail {

inline constexpr Size2D kPreviewSizes[] = {
    {1920, 1080}, {1440, 1080}, {1280, 960}, {1280, 720},
    {1024, 768},  {800, 600},   {720, 480},  {640, 480},
    {352, 288},   {320, 240},
};

inline constexpr Size2D kRearJpegSizes[] = {
    {3264, 2448}, {3264, 1836}, {2592, 1944}, {2560, 1440},
    {2048, 1536}, {1920, 1080}, {1440, 1080}, {1280, 960},
    {1280, 720},  {1024, 768},  {800, 600},   {640, 480},
    {320, 240},
};

inline constexpr Size2D kFrontJpegSizes[] = {
    {1920, 1080}, {1440, 1080}, {1280, 960}, {1280, 720},
    {1024, 768},  {800, 600},   {640, 480},  {320, 240},
};

inline constexpr Size2D kThumbSizes[] = {
    {0, 0}, {320, 180}, {320, 240}, {480, 320}, {640, 360}, {640, 480},
};

inline constexpr FpsRange kFpsRanges[] = {
    {15, 30}, {30, 30},
};

inline constexpr SensorProfile kProfiles[kCameraCount] = {
    // Rear IMX134
    {
        0, false, 0,
        {3264, 2448}, 3.62f, 2.71f, 3.4f, 2.4f, 4.0f,
        false, true, 10.0f,
        -4, 4, 1, 2,
        8u * 1024u * 1024u,
        kPreviewSizes, std::size(kPreviewSizes),
        kRearJpegSizes, std::size(kRearJpegSizes),
        kThumbSizes, std::size(kThumbSizes),
        kFpsRanges, std::size(kFpsRanges),
    },
    // Front S5K6B2
    {
        1, true, 0,
        {1920, 1080}, 2.60f, 1.46f, 1.86f, 2.4f, 4.0f,
        false, false, 0.0f,
        -4, 4, 1, 2,
        4u * 1024u * 1024u,
        kPreviewSizes, std::size(kPreviewSizes),
        kFrontJpegSizes, std::size(kFrontJpegSizes),
        kThumbSizes, std::size(kThumbSizes),
        kFpsRanges, std::size(kFpsRanges),
    },
};

}  // namespace detail

inline const SensorProfile* getSensorProfile(int id) {
    if (id < 0 || id >= kCameraCount) return nullptr;
    return &detail::kProfiles[id];
}

inline int parseCameraId(const char* name) {
    if (!name || name[0] == '\0' || name[1] != '\0') return -1;
    if (name[0] == '0') return 0;
    if (name[0] == '1') return 1;
    return -1;
}

inline bool isSupportedPreviewFormat(int format) {
    return format == kFmtImplDefined || format == kFmtYCbCr420_888;
}

inline bool isSupportedBlobDataSpace(int32_t dataSpace) {
    return dataSpace == kDataspaceUnknown ||
           dataSpace == kDataspaceV0Jfif ||
           dataSpace == kDataspaceJfifLegacy;
}

inline bool sizeInList(uint32_t width, uint32_t height, const Size2D* list, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        if (list[i].width == width && list[i].height == height) return true;
    }
    return false;
}

struct StreamSpec {
    int streamType = 0;   // 0 = OUTPUT
    uint32_t width = 0;
    uint32_t height = 0;
    int format = 0;
    int rotation = 0;     // 0 = ROTATION_0
    uint32_t usage = 0;
    int32_t dataSpace = 0;
};

struct StreamPlan {
    Size2D previewSize;
    Size2D jpegSize;
    bool hasPreview;
    bool hasJpeg;
};

inline bool validateStreamConfig(const SensorProfile& profile,
                                 const StreamSpec* streams,
                                 size_t count,
                                 StreamPlan& outPlan) {
    if (!streams || count == 0 || count > kMaxOutputStreams) return false;
    size_t yuvCount = 0;
    size_t blobCount = 0;
    uint32_t maxYuvW = 0;
    uint32_t maxYuvH = 0;
    Size2D bestPreview{0, 0};
    Size2D bestJpeg{profile.jpegSizes[0].width, profile.jpegSizes[0].height};

    for (size_t i = 0; i < count; ++i) {
        const auto& s = streams[i];
        if (s.streamType != 0) return false;
        if (s.rotation != 0) return false;
        if ((s.usage & kUsageProtected) != 0) return false;
        if (s.width == 0 || s.height == 0 || (s.width & 1) || (s.height & 1)) return false;

        if (s.format == kFmtBlob) {
            if (!isSupportedBlobDataSpace(s.dataSpace)) return false;
            if (!sizeInList(s.width, s.height, profile.jpegSizes, profile.jpegSizeCount)) {
                return false;
            }
            ++blobCount;
            bestJpeg = {s.width, s.height};
        } else if (isSupportedPreviewFormat(s.format)) {
            if (!sizeInList(s.width, s.height, profile.previewSizes, profile.previewSizeCount)) {
                return false;
            }
            ++yuvCount;
            if (s.width > maxYuvW) maxYuvW = s.width;
            if (s.height > maxYuvH) maxYuvH = s.height;
            const uint64_t area = static_cast<uint64_t>(s.width) * s.height;
            const uint64_t bestArea = static_cast<uint64_t>(bestPreview.width) * bestPreview.height;
            if (area > bestArea) {
                bestPreview = {s.width, s.height};
            }
        } else {
            return false;
        }
    }

    if (blobCount > 1 || yuvCount > 2) return false;

    if (yuvCount > 1 && (bestPreview.width < maxYuvW || bestPreview.height < maxYuvH)) {
        Size2D cover{0, 0};
        uint64_t coverArea = UINT64_MAX;
        for (size_t i = 0; i < profile.previewSizeCount; ++i) {
            const auto& cand = profile.previewSizes[i];
            if (cand.width >= maxYuvW && cand.height >= maxYuvH) {
                const uint64_t area = static_cast<uint64_t>(cand.width) * cand.height;
                if (area < coverArea) {
                    cover = cand;
                    coverArea = area;
                }
            }
        }
        if (cover.width > 0) {
            bestPreview = cover;
        }
    }

    if (yuvCount == 0) {
        bestPreview = {1280, 720};
    }

    outPlan.previewSize = bestPreview;
    outPlan.jpegSize = bestJpeg;
    outPlan.hasPreview = (yuvCount > 0);
    outPlan.hasJpeg = (blobCount > 0);
    return true;
}

}  // namespace chagall
