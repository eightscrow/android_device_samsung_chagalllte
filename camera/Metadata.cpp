// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#include "Metadata.h"

#include <android/log.h>
#include <hardware/camera3.h>
#include <system/graphics.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "ChagallCameraHAL", __VA_ARGS__)

namespace chagall {

namespace {

class MetaBuilder {
public:
    MetaBuilder(size_t entries, size_t dataBytes)
        : meta_(allocate_camera_metadata(entries, dataBytes)) {}

    ~MetaBuilder() {
        if (meta_) free_camera_metadata(meta_);
    }

    MetaBuilder(const MetaBuilder&) = delete;
    MetaBuilder& operator=(const MetaBuilder&) = delete;

    void addU8(uint32_t tag, uint8_t v) { addRaw(tag, &v, 1); }
    void addU8(uint32_t tag, const uint8_t* v, size_t n) { addRaw(tag, v, n); }
    void addI32(uint32_t tag, int32_t v) { addRaw(tag, &v, 1); }
    void addI32(uint32_t tag, const int32_t* v, size_t n) { addRaw(tag, v, n); }
    void addI64(uint32_t tag, int64_t v) { addRaw(tag, &v, 1); }
    void addI64(uint32_t tag, const int64_t* v, size_t n) { addRaw(tag, v, n); }
    void addF32(uint32_t tag, float v) { addRaw(tag, &v, 1); }
    void addF32(uint32_t tag, const float* v, size_t n) { addRaw(tag, v, n); }
    void addRat(uint32_t tag, int32_t num, int32_t den) {
        camera_metadata_rational_t r{num, den};
        addRaw(tag, &r, 1);
    }

    camera_metadata_t* finish() {
        if (!meta_ || failed_) {
            if (meta_) {
                free_camera_metadata(meta_);
                meta_ = nullptr;
            }
            return nullptr;
        }
        sort_camera_metadata(meta_);
        if (validate_camera_metadata_structure(meta_, nullptr) != 0) {
            LOGE("validate_camera_metadata_structure failed");
            free_camera_metadata(meta_);
            meta_ = nullptr;
            return nullptr;
        }
        camera_metadata_t* out = meta_;
        meta_ = nullptr;
        return out;
    }

private:
    void addRaw(uint32_t tag, const void* data, size_t count) {
        if (!meta_ || failed_) return;
        if (add_camera_metadata_entry(meta_, tag, data, count) != 0) {
            LOGE("add_camera_metadata_entry failed for tag 0x%x (count=%zu)", tag, count);
            failed_ = true;
        }
    }

    camera_metadata_t* meta_ = nullptr;
    bool failed_ = false;
};

constexpr int32_t kRequestKeys[] = {
    ANDROID_COLOR_CORRECTION_ABERRATION_MODE,
    ANDROID_CONTROL_AE_ANTIBANDING_MODE,
    ANDROID_CONTROL_AE_EXPOSURE_COMPENSATION,
    ANDROID_CONTROL_AE_LOCK,
    ANDROID_CONTROL_AE_MODE,
    ANDROID_CONTROL_AE_PRECAPTURE_TRIGGER,
    ANDROID_CONTROL_AE_TARGET_FPS_RANGE,
    ANDROID_CONTROL_AF_MODE,
    ANDROID_CONTROL_AF_TRIGGER,
    ANDROID_CONTROL_AWB_LOCK,
    ANDROID_CONTROL_AWB_MODE,
    ANDROID_CONTROL_CAPTURE_INTENT,
    ANDROID_CONTROL_EFFECT_MODE,
    ANDROID_CONTROL_MODE,
    ANDROID_CONTROL_SCENE_MODE,
    ANDROID_CONTROL_VIDEO_STABILIZATION_MODE,
    ANDROID_FLASH_MODE,
    ANDROID_JPEG_GPS_COORDINATES,
    ANDROID_JPEG_GPS_TIMESTAMP,
    ANDROID_JPEG_ORIENTATION,
    ANDROID_JPEG_QUALITY,
    ANDROID_JPEG_THUMBNAIL_QUALITY,
    ANDROID_JPEG_THUMBNAIL_SIZE,
    ANDROID_NOISE_REDUCTION_MODE,
    ANDROID_SCALER_CROP_REGION,
    ANDROID_STATISTICS_FACE_DETECT_MODE,
};

constexpr int32_t kResultKeys[] = {
    ANDROID_COLOR_CORRECTION_ABERRATION_MODE,
    ANDROID_CONTROL_AE_ANTIBANDING_MODE,
    ANDROID_CONTROL_AE_EXPOSURE_COMPENSATION,
    ANDROID_CONTROL_AE_LOCK,
    ANDROID_CONTROL_AE_MODE,
    ANDROID_CONTROL_AE_PRECAPTURE_TRIGGER,
    ANDROID_CONTROL_AE_STATE,
    ANDROID_CONTROL_AE_TARGET_FPS_RANGE,
    ANDROID_CONTROL_AF_MODE,
    ANDROID_CONTROL_AF_STATE,
    ANDROID_CONTROL_AF_TRIGGER,
    ANDROID_CONTROL_AWB_LOCK,
    ANDROID_CONTROL_AWB_MODE,
    ANDROID_CONTROL_AWB_STATE,
    ANDROID_CONTROL_CAPTURE_INTENT,
    ANDROID_CONTROL_EFFECT_MODE,
    ANDROID_CONTROL_MODE,
    ANDROID_CONTROL_SCENE_MODE,
    ANDROID_CONTROL_VIDEO_STABILIZATION_MODE,
    ANDROID_FLASH_MODE,
    ANDROID_FLASH_STATE,
    ANDROID_JPEG_ORIENTATION,
    ANDROID_JPEG_QUALITY,
    ANDROID_JPEG_THUMBNAIL_QUALITY,
    ANDROID_JPEG_THUMBNAIL_SIZE,
    ANDROID_LENS_APERTURE,
    ANDROID_LENS_FOCAL_LENGTH,
    ANDROID_LENS_FOCUS_DISTANCE,
    ANDROID_LENS_STATE,
    ANDROID_NOISE_REDUCTION_MODE,
    ANDROID_REQUEST_PIPELINE_DEPTH,
    ANDROID_SCALER_CROP_REGION,
    ANDROID_SENSOR_TIMESTAMP,
    ANDROID_STATISTICS_FACE_DETECT_MODE,
    ANDROID_STATISTICS_SCENE_FLICKER,
};

constexpr int32_t kCharacteristicsKeys[] = {
    ANDROID_COLOR_CORRECTION_AVAILABLE_ABERRATION_MODES,
    ANDROID_CONTROL_AE_AVAILABLE_ANTIBANDING_MODES,
    ANDROID_CONTROL_AE_AVAILABLE_MODES,
    ANDROID_CONTROL_AE_AVAILABLE_TARGET_FPS_RANGES,
    ANDROID_CONTROL_AE_COMPENSATION_RANGE,
    ANDROID_CONTROL_AE_COMPENSATION_STEP,
    ANDROID_CONTROL_AE_LOCK_AVAILABLE,
    ANDROID_CONTROL_AF_AVAILABLE_MODES,
    ANDROID_CONTROL_AVAILABLE_EFFECTS,
    ANDROID_CONTROL_AVAILABLE_MODES,
    ANDROID_CONTROL_AVAILABLE_SCENE_MODES,
    ANDROID_CONTROL_AVAILABLE_VIDEO_STABILIZATION_MODES,
    ANDROID_CONTROL_AWB_AVAILABLE_MODES,
    ANDROID_CONTROL_AWB_LOCK_AVAILABLE,
    ANDROID_CONTROL_MAX_REGIONS,
    ANDROID_FLASH_INFO_AVAILABLE,
    ANDROID_INFO_SUPPORTED_HARDWARE_LEVEL,
    ANDROID_JPEG_AVAILABLE_THUMBNAIL_SIZES,
    ANDROID_JPEG_MAX_SIZE,
    ANDROID_LENS_FACING,
    ANDROID_LENS_INFO_AVAILABLE_APERTURES,
    ANDROID_LENS_INFO_AVAILABLE_FOCAL_LENGTHS,
    ANDROID_LENS_INFO_FOCUS_DISTANCE_CALIBRATION,
    ANDROID_LENS_INFO_HYPERFOCAL_DISTANCE,
    ANDROID_LENS_INFO_MINIMUM_FOCUS_DISTANCE,
    ANDROID_NOISE_REDUCTION_AVAILABLE_NOISE_REDUCTION_MODES,
    ANDROID_REQUEST_AVAILABLE_CAPABILITIES,
    ANDROID_REQUEST_MAX_NUM_INPUT_STREAMS,
    ANDROID_REQUEST_MAX_NUM_OUTPUT_STREAMS,
    ANDROID_REQUEST_PARTIAL_RESULT_COUNT,
    ANDROID_REQUEST_PIPELINE_MAX_DEPTH,
    ANDROID_SCALER_AVAILABLE_MAX_DIGITAL_ZOOM,
    ANDROID_SCALER_AVAILABLE_MIN_FRAME_DURATIONS,
    ANDROID_SCALER_AVAILABLE_STALL_DURATIONS,
    ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS,
    ANDROID_SCALER_CROPPING_TYPE,
    ANDROID_SENSOR_INFO_ACTIVE_ARRAY_SIZE,
    ANDROID_SENSOR_INFO_PHYSICAL_SIZE,
    ANDROID_SENSOR_INFO_PIXEL_ARRAY_SIZE,
    ANDROID_SENSOR_INFO_PRE_CORRECTION_ACTIVE_ARRAY_SIZE,
    ANDROID_SENSOR_INFO_TIMESTAMP_SOURCE,
    ANDROID_SENSOR_ORIENTATION,
    ANDROID_STATISTICS_INFO_AVAILABLE_FACE_DETECT_MODES,
    ANDROID_STATISTICS_INFO_MAX_FACE_COUNT,
    ANDROID_SYNC_MAX_LATENCY,
};

bool isSupportedAwbMode(uint8_t mode) {
    return mode == ANDROID_CONTROL_AWB_MODE_AUTO ||
           mode == ANDROID_CONTROL_AWB_MODE_INCANDESCENT ||
           mode == ANDROID_CONTROL_AWB_MODE_FLUORESCENT ||
           mode == ANDROID_CONTROL_AWB_MODE_DAYLIGHT ||
           mode == ANDROID_CONTROL_AWB_MODE_CLOUDY_DAYLIGHT;
}

bool isSupportedAntibanding(uint8_t mode) {
    return mode == ANDROID_CONTROL_AE_ANTIBANDING_MODE_OFF ||
           mode == ANDROID_CONTROL_AE_ANTIBANDING_MODE_50HZ ||
           mode == ANDROID_CONTROL_AE_ANTIBANDING_MODE_60HZ ||
           mode == ANDROID_CONTROL_AE_ANTIBANDING_MODE_AUTO;
}

bool isSupportedAfMode(uint8_t mode, bool hasAutoFocus) {
    if (!hasAutoFocus) return mode == ANDROID_CONTROL_AF_MODE_OFF;
    return mode == ANDROID_CONTROL_AF_MODE_OFF ||
           mode == ANDROID_CONTROL_AF_MODE_AUTO ||
           mode == ANDROID_CONTROL_AF_MODE_MACRO ||
           mode == ANDROID_CONTROL_AF_MODE_CONTINUOUS_VIDEO ||
           mode == ANDROID_CONTROL_AF_MODE_CONTINUOUS_PICTURE;
}

bool isSupportedIntent(uint8_t intent) {
    return intent == ANDROID_CONTROL_CAPTURE_INTENT_PREVIEW ||
           intent == ANDROID_CONTROL_CAPTURE_INTENT_STILL_CAPTURE ||
           intent == ANDROID_CONTROL_CAPTURE_INTENT_VIDEO_RECORD ||
           intent == ANDROID_CONTROL_CAPTURE_INTENT_VIDEO_SNAPSHOT ||
           intent == ANDROID_CONTROL_CAPTURE_INTENT_ZERO_SHUTTER_LAG;
}

void computeCenteredCrop(const SensorProfile& profile, int32_t zoomIndex, int32_t outCrop[4]) {
    const int32_t clampedIdx = std::clamp(zoomIndex, 0, 30);
    const float ratio = 1.0f + static_cast<float>(clampedIdx) * 0.1f;
    const int32_t activeW = static_cast<int32_t>(profile.activeArray.width);
    const int32_t activeH = static_cast<int32_t>(profile.activeArray.height);
    int32_t cropW = std::clamp(static_cast<int32_t>(std::lround(activeW / ratio)), 2, activeW);
    int32_t cropH = std::clamp(static_cast<int32_t>(std::lround(activeH / ratio)), 2, activeH);
    cropW &= ~1;
    cropH &= ~1;
    outCrop[0] = ((activeW - cropW) / 2) & ~1;
    outCrop[1] = ((activeH - cropH) / 2) & ~1;
    outCrop[2] = cropW;
    outCrop[3] = cropH;
}

}  // namespace

camera_metadata_t* buildStaticMetadata(int cameraId) {
    const SensorProfile* p = getSensorProfile(cameraId);
    if (!p) return nullptr;

    MetaBuilder b(128, 16384);

    b.addU8(ANDROID_INFO_SUPPORTED_HARDWARE_LEVEL, ANDROID_INFO_SUPPORTED_HARDWARE_LEVEL_LEGACY);
    const uint8_t caps[] = {ANDROID_REQUEST_AVAILABLE_CAPABILITIES_BACKWARD_COMPATIBLE};
    b.addU8(ANDROID_REQUEST_AVAILABLE_CAPABILITIES, caps, std::size(caps));

    const int32_t activeArray[4] = {
        0, 0, static_cast<int32_t>(p->activeArray.width),
        static_cast<int32_t>(p->activeArray.height),
    };
    const int32_t pixelArray[2] = {
        static_cast<int32_t>(p->activeArray.width),
        static_cast<int32_t>(p->activeArray.height),
    };
    const float physSize[2] = {p->physicalWidthMm, p->physicalHeightMm};
    b.addI32(ANDROID_SENSOR_INFO_ACTIVE_ARRAY_SIZE, activeArray, 4);
    b.addI32(ANDROID_SENSOR_INFO_PRE_CORRECTION_ACTIVE_ARRAY_SIZE, activeArray, 4);
    b.addI32(ANDROID_SENSOR_INFO_PIXEL_ARRAY_SIZE, pixelArray, 2);
    b.addF32(ANDROID_SENSOR_INFO_PHYSICAL_SIZE, physSize, 2);
    b.addI32(ANDROID_SENSOR_ORIENTATION, p->orientation);
    b.addU8(ANDROID_SENSOR_INFO_TIMESTAMP_SOURCE, ANDROID_SENSOR_INFO_TIMESTAMP_SOURCE_UNKNOWN);

    b.addU8(ANDROID_LENS_FACING, p->isFront ? ANDROID_LENS_FACING_FRONT : ANDROID_LENS_FACING_BACK);
    b.addF32(ANDROID_LENS_INFO_AVAILABLE_FOCAL_LENGTHS, p->focalLengthMm);
    b.addF32(ANDROID_LENS_INFO_AVAILABLE_APERTURES, p->aperture);
    b.addF32(ANDROID_LENS_INFO_MINIMUM_FOCUS_DISTANCE, p->minFocusDistance);
    b.addF32(ANDROID_LENS_INFO_HYPERFOCAL_DISTANCE, p->hasAutoFocus ? 0.5f : 0.0f);
    b.addU8(ANDROID_LENS_INFO_FOCUS_DISTANCE_CALIBRATION,
            ANDROID_LENS_INFO_FOCUS_DISTANCE_CALIBRATION_UNCALIBRATED);

    b.addU8(ANDROID_FLASH_INFO_AVAILABLE,
            p->hasFlash ? ANDROID_FLASH_INFO_AVAILABLE_TRUE : ANDROID_FLASH_INFO_AVAILABLE_FALSE);

    const uint8_t antibanding[] = {
        ANDROID_CONTROL_AE_ANTIBANDING_MODE_OFF,
        ANDROID_CONTROL_AE_ANTIBANDING_MODE_50HZ,
        ANDROID_CONTROL_AE_ANTIBANDING_MODE_60HZ,
        ANDROID_CONTROL_AE_ANTIBANDING_MODE_AUTO,
    };
    b.addU8(ANDROID_CONTROL_AE_AVAILABLE_ANTIBANDING_MODES, antibanding, std::size(antibanding));

    const uint8_t aeModes[] = {ANDROID_CONTROL_AE_MODE_ON};
    b.addU8(ANDROID_CONTROL_AE_AVAILABLE_MODES, aeModes, std::size(aeModes));

    std::vector<int32_t> fpsRanges;
    fpsRanges.reserve(p->fpsRangeCount * 2);
    for (size_t i = 0; i < p->fpsRangeCount; ++i) {
        fpsRanges.push_back(p->fpsRanges[i].minFps);
        fpsRanges.push_back(p->fpsRanges[i].maxFps);
    }
    b.addI32(ANDROID_CONTROL_AE_AVAILABLE_TARGET_FPS_RANGES, fpsRanges.data(), fpsRanges.size());

    const int32_t aeCompRange[2] = {p->aeCompMin, p->aeCompMax};
    b.addI32(ANDROID_CONTROL_AE_COMPENSATION_RANGE, aeCompRange, 2);
    b.addRat(ANDROID_CONTROL_AE_COMPENSATION_STEP, p->aeCompStepNum, p->aeCompStepDen);
    b.addU8(ANDROID_CONTROL_AE_LOCK_AVAILABLE, ANDROID_CONTROL_AE_LOCK_AVAILABLE_FALSE);
    b.addU8(ANDROID_CONTROL_AWB_LOCK_AVAILABLE, ANDROID_CONTROL_AWB_LOCK_AVAILABLE_FALSE);

    if (p->hasAutoFocus) {
        const uint8_t afModes[] = {
            ANDROID_CONTROL_AF_MODE_OFF,
            ANDROID_CONTROL_AF_MODE_AUTO,
            ANDROID_CONTROL_AF_MODE_MACRO,
            ANDROID_CONTROL_AF_MODE_CONTINUOUS_VIDEO,
            ANDROID_CONTROL_AF_MODE_CONTINUOUS_PICTURE,
        };
        b.addU8(ANDROID_CONTROL_AF_AVAILABLE_MODES, afModes, std::size(afModes));
    } else {
        const uint8_t afModes[] = {ANDROID_CONTROL_AF_MODE_OFF};
        b.addU8(ANDROID_CONTROL_AF_AVAILABLE_MODES, afModes, std::size(afModes));
    }

    const uint8_t awbModes[] = {
        ANDROID_CONTROL_AWB_MODE_AUTO,
        ANDROID_CONTROL_AWB_MODE_INCANDESCENT,
        ANDROID_CONTROL_AWB_MODE_FLUORESCENT,
        ANDROID_CONTROL_AWB_MODE_DAYLIGHT,
        ANDROID_CONTROL_AWB_MODE_CLOUDY_DAYLIGHT,
    };
    b.addU8(ANDROID_CONTROL_AWB_AVAILABLE_MODES, awbModes, std::size(awbModes));

    const uint8_t ctrlModes[] = {ANDROID_CONTROL_MODE_AUTO};
    b.addU8(ANDROID_CONTROL_AVAILABLE_MODES, ctrlModes, std::size(ctrlModes));
    const uint8_t sceneModes[] = {ANDROID_CONTROL_SCENE_MODE_DISABLED};
    b.addU8(ANDROID_CONTROL_AVAILABLE_SCENE_MODES, sceneModes, std::size(sceneModes));
    const uint8_t effects[] = {ANDROID_CONTROL_EFFECT_MODE_OFF};
    b.addU8(ANDROID_CONTROL_AVAILABLE_EFFECTS, effects, std::size(effects));
    const uint8_t stabModes[] = {ANDROID_CONTROL_VIDEO_STABILIZATION_MODE_OFF};
    b.addU8(ANDROID_CONTROL_AVAILABLE_VIDEO_STABILIZATION_MODES, stabModes, std::size(stabModes));
    const int32_t maxRegions[3] = {0, 0, 0};
    b.addI32(ANDROID_CONTROL_MAX_REGIONS, maxRegions, 3);

    const uint8_t aberration[] = {ANDROID_COLOR_CORRECTION_ABERRATION_MODE_OFF};
    b.addU8(ANDROID_COLOR_CORRECTION_AVAILABLE_ABERRATION_MODES, aberration, std::size(aberration));
    const uint8_t nrModes[] = {ANDROID_NOISE_REDUCTION_MODE_FAST};
    b.addU8(ANDROID_NOISE_REDUCTION_AVAILABLE_NOISE_REDUCTION_MODES, nrModes, std::size(nrModes));

    std::vector<int32_t> streamConfigs;
    std::vector<int64_t> minDurations;
    std::vector<int64_t> stallDurations;
    auto pushStream = [&](int32_t fmt, uint32_t w, uint32_t h, int64_t minNs, int64_t stallNs) {
        streamConfigs.push_back(fmt);
        streamConfigs.push_back(static_cast<int32_t>(w));
        streamConfigs.push_back(static_cast<int32_t>(h));
        streamConfigs.push_back(ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS_OUTPUT);

        minDurations.push_back(fmt);
        minDurations.push_back(static_cast<int64_t>(w));
        minDurations.push_back(static_cast<int64_t>(h));
        minDurations.push_back(minNs);

        stallDurations.push_back(fmt);
        stallDurations.push_back(static_cast<int64_t>(w));
        stallDurations.push_back(static_cast<int64_t>(h));
        stallDurations.push_back(stallNs);
    };

    constexpr int64_t kFrame30Ns = 33333333LL;
    constexpr int64_t kBlobStallNs = 250000000LL;
    for (size_t i = 0; i < p->previewSizeCount; ++i) {
        const auto s = p->previewSizes[i];
        pushStream(HAL_PIXEL_FORMAT_IMPLEMENTATION_DEFINED, s.width, s.height, kFrame30Ns, 0);
        pushStream(HAL_PIXEL_FORMAT_YCbCr_420_888, s.width, s.height, kFrame30Ns, 0);
    }
    for (size_t i = 0; i < p->jpegSizeCount; ++i) {
        const auto s = p->jpegSizes[i];
        pushStream(HAL_PIXEL_FORMAT_BLOB, s.width, s.height, kFrame30Ns, kBlobStallNs);
    }

    b.addI32(ANDROID_SCALER_AVAILABLE_STREAM_CONFIGURATIONS,
             streamConfigs.data(), streamConfigs.size());
    b.addI64(ANDROID_SCALER_AVAILABLE_MIN_FRAME_DURATIONS,
             minDurations.data(), minDurations.size());
    b.addI64(ANDROID_SCALER_AVAILABLE_STALL_DURATIONS,
             stallDurations.data(), stallDurations.size());
    b.addF32(ANDROID_SCALER_AVAILABLE_MAX_DIGITAL_ZOOM, p->maxDigitalZoom);
    b.addU8(ANDROID_SCALER_CROPPING_TYPE, ANDROID_SCALER_CROPPING_TYPE_CENTER_ONLY);

    std::vector<int32_t> thumbs;
    thumbs.reserve(p->thumbSizeCount * 2);
    for (size_t i = 0; i < p->thumbSizeCount; ++i) {
        thumbs.push_back(static_cast<int32_t>(p->thumbSizes[i].width));
        thumbs.push_back(static_cast<int32_t>(p->thumbSizes[i].height));
    }
    b.addI32(ANDROID_JPEG_AVAILABLE_THUMBNAIL_SIZES, thumbs.data(), thumbs.size());
    b.addI32(ANDROID_JPEG_MAX_SIZE, static_cast<int32_t>(p->maxJpegBytes));

    const int32_t maxOutputStreams[3] = {0, 2, 1};
    b.addI32(ANDROID_REQUEST_MAX_NUM_OUTPUT_STREAMS, maxOutputStreams, 3);
    b.addI32(ANDROID_REQUEST_MAX_NUM_INPUT_STREAMS, 0);
    b.addU8(ANDROID_REQUEST_PIPELINE_MAX_DEPTH, 4);
    b.addI32(ANDROID_REQUEST_PARTIAL_RESULT_COUNT, 1);
    b.addI32(ANDROID_SYNC_MAX_LATENCY, ANDROID_SYNC_MAX_LATENCY_UNKNOWN);

    const uint8_t faceModes[] = {ANDROID_STATISTICS_FACE_DETECT_MODE_OFF};
    b.addU8(ANDROID_STATISTICS_INFO_AVAILABLE_FACE_DETECT_MODES, faceModes, std::size(faceModes));
    b.addI32(ANDROID_STATISTICS_INFO_MAX_FACE_COUNT, 0);

    b.addI32(ANDROID_REQUEST_AVAILABLE_REQUEST_KEYS, kRequestKeys, std::size(kRequestKeys));
    b.addI32(ANDROID_REQUEST_AVAILABLE_RESULT_KEYS, kResultKeys, std::size(kResultKeys));
    b.addI32(ANDROID_REQUEST_AVAILABLE_CHARACTERISTICS_KEYS,
             kCharacteristicsKeys, std::size(kCharacteristicsKeys));

    return b.finish();
}

camera_metadata_t* buildRequestTemplate(int cameraId, int templateType) {
    const SensorProfile* p = getSensorProfile(cameraId);
    if (!p) return nullptr;

    uint8_t intent = ANDROID_CONTROL_CAPTURE_INTENT_PREVIEW;
    uint8_t afMode = p->hasAutoFocus ? ANDROID_CONTROL_AF_MODE_CONTINUOUS_PICTURE
                                     : ANDROID_CONTROL_AF_MODE_OFF;
    int32_t fps[2] = {15, 30};

    switch (templateType) {
        case CAMERA3_TEMPLATE_PREVIEW:
            intent = ANDROID_CONTROL_CAPTURE_INTENT_PREVIEW;
            break;
        case CAMERA3_TEMPLATE_STILL_CAPTURE:
            intent = ANDROID_CONTROL_CAPTURE_INTENT_STILL_CAPTURE;
            break;
        case CAMERA3_TEMPLATE_VIDEO_RECORD:
            intent = ANDROID_CONTROL_CAPTURE_INTENT_VIDEO_RECORD;
            if (p->hasAutoFocus) afMode = ANDROID_CONTROL_AF_MODE_CONTINUOUS_VIDEO;
            fps[0] = 30;
            fps[1] = 30;
            break;
        case CAMERA3_TEMPLATE_VIDEO_SNAPSHOT:
            intent = ANDROID_CONTROL_CAPTURE_INTENT_VIDEO_SNAPSHOT;
            if (p->hasAutoFocus) afMode = ANDROID_CONTROL_AF_MODE_CONTINUOUS_VIDEO;
            fps[0] = 30;
            fps[1] = 30;
            break;
        case CAMERA3_TEMPLATE_ZERO_SHUTTER_LAG:
            intent = ANDROID_CONTROL_CAPTURE_INTENT_ZERO_SHUTTER_LAG;
            break;
        default:
            return nullptr;
    }

    MetaBuilder b(48, 2048);
    b.addU8(ANDROID_CONTROL_CAPTURE_INTENT, intent);
    b.addU8(ANDROID_CONTROL_MODE, ANDROID_CONTROL_MODE_AUTO);
    b.addU8(ANDROID_CONTROL_AE_MODE, ANDROID_CONTROL_AE_MODE_ON);
    b.addU8(ANDROID_CONTROL_AE_LOCK, ANDROID_CONTROL_AE_LOCK_OFF);
    b.addI32(ANDROID_CONTROL_AE_EXPOSURE_COMPENSATION, 0);
    b.addI32(ANDROID_CONTROL_AE_TARGET_FPS_RANGE, fps, 2);
    b.addU8(ANDROID_CONTROL_AE_ANTIBANDING_MODE, ANDROID_CONTROL_AE_ANTIBANDING_MODE_AUTO);
    b.addU8(ANDROID_CONTROL_AE_PRECAPTURE_TRIGGER, ANDROID_CONTROL_AE_PRECAPTURE_TRIGGER_IDLE);
    b.addU8(ANDROID_CONTROL_AF_MODE, afMode);
    b.addU8(ANDROID_CONTROL_AF_TRIGGER, ANDROID_CONTROL_AF_TRIGGER_IDLE);
    b.addU8(ANDROID_CONTROL_AWB_MODE, ANDROID_CONTROL_AWB_MODE_AUTO);
    b.addU8(ANDROID_CONTROL_AWB_LOCK, ANDROID_CONTROL_AWB_LOCK_OFF);
    b.addU8(ANDROID_CONTROL_EFFECT_MODE, ANDROID_CONTROL_EFFECT_MODE_OFF);
    b.addU8(ANDROID_CONTROL_SCENE_MODE, ANDROID_CONTROL_SCENE_MODE_DISABLED);
    b.addU8(ANDROID_CONTROL_VIDEO_STABILIZATION_MODE, ANDROID_CONTROL_VIDEO_STABILIZATION_MODE_OFF);
    b.addU8(ANDROID_FLASH_MODE, ANDROID_FLASH_MODE_OFF);
    b.addU8(ANDROID_COLOR_CORRECTION_ABERRATION_MODE, ANDROID_COLOR_CORRECTION_ABERRATION_MODE_OFF);
    b.addU8(ANDROID_NOISE_REDUCTION_MODE, ANDROID_NOISE_REDUCTION_MODE_FAST);
    b.addU8(ANDROID_STATISTICS_FACE_DETECT_MODE, ANDROID_STATISTICS_FACE_DETECT_MODE_OFF);

    const int32_t crop[4] = {
        0, 0, static_cast<int32_t>(p->activeArray.width),
        static_cast<int32_t>(p->activeArray.height),
    };
    b.addI32(ANDROID_SCALER_CROP_REGION, crop, 4);

    b.addI32(ANDROID_JPEG_ORIENTATION, 0);
    b.addU8(ANDROID_JPEG_QUALITY, 95);
    b.addU8(ANDROID_JPEG_THUMBNAIL_QUALITY, 85);
    const int32_t thumb[2] = {320, 240};
    b.addI32(ANDROID_JPEG_THUMBNAIL_SIZE, thumb, 2);

    return b.finish();
}

bool parseRequestControls(const SensorProfile& profile,
                          const camera_metadata_t* settings,
                          const BackendControls& fallback,
                          BackendControls& outControls,
                          uint8_t& outAfTrigger,
                          uint8_t& outAeTrigger) {
    outControls = fallback;
    outControls.flashMode = 0;
    if (!profile.hasAutoFocus) {
        outControls.afMode = ANDROID_CONTROL_AF_MODE_OFF;
    }
    outControls.hasGps = false;
    outControls.gpsLat = 0.0;
    outControls.gpsLon = 0.0;
    outControls.gpsAlt = 0.0;
    outControls.gpsTime = 0;
    outAfTrigger = kAfTriggerIdle;
    outAeTrigger = ANDROID_CONTROL_AE_PRECAPTURE_TRIGGER_IDLE;

    if (!settings) return true;
    if (validate_camera_metadata_structure(settings, nullptr) != 0) return false;

    camera_metadata_ro_entry_t e{};
    if (find_camera_metadata_ro_entry(settings, ANDROID_CONTROL_CAPTURE_INTENT, &e) == 0 &&
        e.type == TYPE_BYTE && e.count == 1 && isSupportedIntent(e.data.u8[0])) {
        outControls.captureIntent = e.data.u8[0];
    }
    if (find_camera_metadata_ro_entry(settings, ANDROID_CONTROL_AE_EXPOSURE_COMPENSATION, &e) == 0 &&
        e.type == TYPE_INT32 && e.count == 1) {
        outControls.aeExposureComp = std::clamp(e.data.i32[0], profile.aeCompMin, profile.aeCompMax);
    }
    if (find_camera_metadata_ro_entry(settings, ANDROID_CONTROL_AE_TARGET_FPS_RANGE, &e) == 0 &&
        e.type == TYPE_INT32 && e.count == 2) {
        const int32_t reqMin = e.data.i32[0];
        const int32_t reqMax = e.data.i32[1];
        for (size_t i = 0; i < profile.fpsRangeCount; ++i) {
            if (profile.fpsRanges[i].minFps == reqMin && profile.fpsRanges[i].maxFps == reqMax) {
                outControls.minFps = reqMin;
                outControls.maxFps = reqMax;
                break;
            }
        }
    }
    if (find_camera_metadata_ro_entry(settings, ANDROID_CONTROL_AWB_MODE, &e) == 0 &&
        e.type == TYPE_BYTE && e.count == 1 && isSupportedAwbMode(e.data.u8[0])) {
        outControls.awbMode = e.data.u8[0];
    }
    if (find_camera_metadata_ro_entry(settings, ANDROID_CONTROL_AE_ANTIBANDING_MODE, &e) == 0 &&
        e.type == TYPE_BYTE && e.count == 1 && isSupportedAntibanding(e.data.u8[0])) {
        outControls.antibanding = e.data.u8[0];
    }
    if (find_camera_metadata_ro_entry(settings, ANDROID_CONTROL_AF_MODE, &e) == 0 &&
        e.type == TYPE_BYTE && e.count == 1 && isSupportedAfMode(e.data.u8[0], profile.hasAutoFocus)) {
        outControls.afMode = e.data.u8[0];
    }
    if (find_camera_metadata_ro_entry(settings, ANDROID_CONTROL_AF_TRIGGER, &e) == 0 &&
        e.type == TYPE_BYTE && e.count == 1) {
        const uint8_t trig = e.data.u8[0];
        if (trig == kAfTriggerIdle || trig == kAfTriggerStart || trig == kAfTriggerCancel) {
            outAfTrigger = trig;
        }
    }
    if (find_camera_metadata_ro_entry(settings, ANDROID_CONTROL_AE_PRECAPTURE_TRIGGER, &e) == 0 &&
        e.type == TYPE_BYTE && e.count == 1) {
        const uint8_t trig = e.data.u8[0];
        if (trig == ANDROID_CONTROL_AE_PRECAPTURE_TRIGGER_IDLE ||
            trig == ANDROID_CONTROL_AE_PRECAPTURE_TRIGGER_START ||
            trig == ANDROID_CONTROL_AE_PRECAPTURE_TRIGGER_CANCEL) {
            outAeTrigger = trig;
        }
    }

    if (find_camera_metadata_ro_entry(settings, ANDROID_JPEG_QUALITY, &e) == 0 &&
        e.type == TYPE_BYTE && e.count == 1) {
        outControls.jpegQuality = std::clamp<uint8_t>(e.data.u8[0], 1, 100);
    }
    if (find_camera_metadata_ro_entry(settings, ANDROID_JPEG_THUMBNAIL_QUALITY, &e) == 0 &&
        e.type == TYPE_BYTE && e.count == 1) {
        outControls.thumbQuality = std::clamp<uint8_t>(e.data.u8[0], 1, 100);
    }
    if (find_camera_metadata_ro_entry(settings, ANDROID_JPEG_THUMBNAIL_SIZE, &e) == 0 &&
        e.type == TYPE_INT32 && e.count == 2 && e.data.i32[0] >= 0 && e.data.i32[1] >= 0) {
        const uint32_t tw = static_cast<uint32_t>(e.data.i32[0]);
        const uint32_t th = static_cast<uint32_t>(e.data.i32[1]);
        if (sizeInList(tw, th, profile.thumbSizes, profile.thumbSizeCount)) {
            outControls.thumbWidth = tw;
            outControls.thumbHeight = th;
        }
    }
    if (find_camera_metadata_ro_entry(settings, ANDROID_JPEG_ORIENTATION, &e) == 0 &&
        e.type == TYPE_INT32 && e.count == 1) {
        const int32_t rot = e.data.i32[0];
        if (rot == 0 || rot == 90 || rot == 180 || rot == 270) {
            outControls.jpegOrientation = rot;
        }
    }
    if (find_camera_metadata_ro_entry(settings, ANDROID_SCALER_CROP_REGION, &e) == 0 &&
        e.type == TYPE_INT32 && e.count == 4 && e.data.i32[2] > 0 && e.data.i32[3] > 0) {
        const float ratioW = static_cast<float>(profile.activeArray.width) /
                             static_cast<float>(e.data.i32[2]);
        const float ratioH = static_cast<float>(profile.activeArray.height) /
                             static_cast<float>(e.data.i32[3]);
        const float ratio = std::max(ratioW, ratioH);
        const float clamped = std::clamp(ratio, 1.0f, profile.maxDigitalZoom);
        outControls.zoomIndex =
            std::clamp<int32_t>(static_cast<int32_t>(std::lround((clamped - 1.0f) * 10.0f)), 0, 30);
    }
    if (find_camera_metadata_ro_entry(settings, ANDROID_JPEG_GPS_COORDINATES, &e) == 0 &&
        e.type == TYPE_DOUBLE && e.count == 3) {
        const double lat = e.data.d[0];
        const double lon = e.data.d[1];
        const double alt = e.data.d[2];
        if (std::isfinite(lat) && std::isfinite(lon) && std::isfinite(alt) &&
            lat >= -90.0 && lat <= 90.0 && lon >= -180.0 && lon <= 180.0) {
            outControls.hasGps = true;
            outControls.gpsLat = lat;
            outControls.gpsLon = lon;
            outControls.gpsAlt = alt;
            camera_metadata_ro_entry_t ts{};
            if (find_camera_metadata_ro_entry(settings, ANDROID_JPEG_GPS_TIMESTAMP, &ts) == 0 &&
                ts.type == TYPE_INT64 && ts.count == 1 && ts.data.i64[0] >= 0) {
                outControls.gpsTime = ts.data.i64[0];
            }
        }
    }
    return true;
}

camera_metadata_t* buildResultMetadata(const SensorProfile& profile, const EngineResult& result) {
    MetaBuilder b(64, 2048);

    const auto& c = result.appliedControls;
    int32_t crop[4]{};
    computeCenteredCrop(profile, c.zoomIndex, crop);

    b.addU8(ANDROID_COLOR_CORRECTION_ABERRATION_MODE, ANDROID_COLOR_CORRECTION_ABERRATION_MODE_OFF);
    b.addU8(ANDROID_CONTROL_AE_ANTIBANDING_MODE, c.antibanding);
    b.addI32(ANDROID_CONTROL_AE_EXPOSURE_COMPENSATION, c.aeExposureComp);
    b.addU8(ANDROID_CONTROL_AE_LOCK, ANDROID_CONTROL_AE_LOCK_OFF);
    b.addU8(ANDROID_CONTROL_AE_MODE, ANDROID_CONTROL_AE_MODE_ON);
    b.addU8(ANDROID_CONTROL_AE_PRECAPTURE_TRIGGER, result.aePrecaptureTrigger);
    b.addU8(ANDROID_CONTROL_AE_STATE, result.aeState);
    const int32_t fps[2] = {c.minFps, c.maxFps};
    b.addI32(ANDROID_CONTROL_AE_TARGET_FPS_RANGE, fps, 2);

    b.addU8(ANDROID_CONTROL_AF_MODE, profile.hasAutoFocus ? c.afMode : ANDROID_CONTROL_AF_MODE_OFF);
    b.addU8(ANDROID_CONTROL_AF_STATE, result.afState);
    b.addU8(ANDROID_CONTROL_AF_TRIGGER, result.afTrigger);

    b.addU8(ANDROID_CONTROL_AWB_LOCK, ANDROID_CONTROL_AWB_LOCK_OFF);
    b.addU8(ANDROID_CONTROL_AWB_MODE, c.awbMode);
    b.addU8(ANDROID_CONTROL_AWB_STATE, result.awbState);

    b.addU8(ANDROID_CONTROL_CAPTURE_INTENT, c.captureIntent);
    b.addU8(ANDROID_CONTROL_EFFECT_MODE, ANDROID_CONTROL_EFFECT_MODE_OFF);
    b.addU8(ANDROID_CONTROL_MODE, ANDROID_CONTROL_MODE_AUTO);
    b.addU8(ANDROID_CONTROL_SCENE_MODE, ANDROID_CONTROL_SCENE_MODE_DISABLED);
    b.addU8(ANDROID_CONTROL_VIDEO_STABILIZATION_MODE, ANDROID_CONTROL_VIDEO_STABILIZATION_MODE_OFF);

    b.addU8(ANDROID_FLASH_MODE, ANDROID_FLASH_MODE_OFF);
    b.addU8(ANDROID_FLASH_STATE, ANDROID_FLASH_STATE_UNAVAILABLE);

    b.addI32(ANDROID_JPEG_ORIENTATION, c.jpegOrientation);
    b.addU8(ANDROID_JPEG_QUALITY, c.jpegQuality);
    b.addU8(ANDROID_JPEG_THUMBNAIL_QUALITY, c.thumbQuality);
    const int32_t thumb[2] = {
        static_cast<int32_t>(c.thumbWidth),
        static_cast<int32_t>(c.thumbHeight),
    };
    b.addI32(ANDROID_JPEG_THUMBNAIL_SIZE, thumb, 2);

    b.addF32(ANDROID_LENS_APERTURE, profile.aperture);
    b.addF32(ANDROID_LENS_FOCAL_LENGTH, profile.focalLengthMm);
    b.addF32(ANDROID_LENS_FOCUS_DISTANCE, 0.0f);
    b.addU8(ANDROID_LENS_STATE, result.lensState);

    b.addU8(ANDROID_NOISE_REDUCTION_MODE, ANDROID_NOISE_REDUCTION_MODE_FAST);
    b.addU8(ANDROID_REQUEST_PIPELINE_DEPTH, 2);
    b.addI32(ANDROID_SCALER_CROP_REGION, crop, 4);
    b.addI64(ANDROID_SENSOR_TIMESTAMP, result.timestampNs);
    b.addU8(ANDROID_STATISTICS_FACE_DETECT_MODE, ANDROID_STATISTICS_FACE_DETECT_MODE_OFF);
    b.addU8(ANDROID_STATISTICS_SCENE_FLICKER, ANDROID_STATISTICS_SCENE_FLICKER_NONE);

    return b.finish();
}

}  // namespace chagall
