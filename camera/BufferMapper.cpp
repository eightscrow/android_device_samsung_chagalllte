// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#include "BufferMapper.h"

#include <log/log.h>
#include <exynos_format.h>
#include <gralloc_priv.h>
#include <hardware/hardware.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <system/graphics.h>

#include "Buffers.h"

#define CAM_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "ChagallCameraHAL", __VA_ARGS__)

namespace chagall {

namespace {

bool isValidMappedPtr(const void* ptr) {
    return ptr != nullptr && ptr != MAP_FAILED;
}

}  // namespace

BufferMapper::BufferMapper() = default;

bool BufferMapper::init() {
    if (gralloc_) return true;
    const hw_module_t* mod = nullptr;
    const int rc = hw_get_module(GRALLOC_HARDWARE_MODULE_ID, &mod);
    if (rc != 0 || !mod) {
        CAM_LOGE("hw_get_module(gralloc) failed rc=%d", rc);
        return false;
    }
    gralloc_ = reinterpret_cast<const gralloc_module_t*>(mod);
    return true;
}

bool BufferMapper::writeYuv(const void* handlePtr, uint32_t streamW, uint32_t streamH,
                            int /*streamFmt*/, const uint8_t* srcNv21, size_t srcBytes,
                            uint32_t srcW, uint32_t srcH) {
    if (!gralloc_ || !handlePtr || !srcNv21 || streamW == 0 || streamH == 0) return false;
    const auto handle = static_cast<buffer_handle_t>(handlePtr);
    if (private_handle_t::validate(handle) != 0) {
        CAM_LOGE("writeYuv: invalid gralloc handle");
        return false;
    }

    const auto* hnd = reinterpret_cast<const private_handle_t*>(handle);
    if ((hnd->flags & GRALLOC_USAGE_PROTECTED) != 0) {
        CAM_LOGE("writeYuv: refusing protected handle");
        return false;
    }
    if (hnd->width < static_cast<int>(streamW) || hnd->height < static_cast<int>(streamH)) {
        CAM_LOGE("writeYuv: handle %dx%d smaller than stream %ux%u",
                 hnd->width, hnd->height, streamW, streamH);
        return false;
    }

    const uint8_t* nv21 = srcNv21;
    size_t nv21Bytes = srcBytes;
    if (srcW != streamW || srcH != streamH) {
        if (streamW > SIZE_MAX / streamH) return false;
        const size_t yLen = static_cast<size_t>(streamW) * streamH;
        if (yLen > SIZE_MAX - yLen / 2) return false;
        const size_t need = yLen + yLen / 2;
        if (scaleScratch_.size() < need) {
            scaleScratch_.resize(need);
        }
        if (!scaleNv21(srcNv21, srcBytes, srcW, srcH,
                       scaleScratch_.data(), scaleScratch_.size(), streamW, streamH)) {
            CAM_LOGE("writeYuv: scaleNv21 %ux%u -> %ux%u failed", srcW, srcH, streamW, streamH);
            return false;
        }
        nv21 = scaleScratch_.data();
        nv21Bytes = need;
    }

    if (streamW > SIZE_MAX / streamH) return false;
    const size_t srcYBytes = static_cast<size_t>(streamW) * streamH;
    const size_t srcVuBytes = srcYBytes / 2;
    if (srcYBytes > SIZE_MAX - srcVuBytes || nv21Bytes < srcYBytes + srcVuBytes) return false;

    if (hnd->format == HAL_PIXEL_FORMAT_EXYNOS_YCrCb_420_SP_M ||
        hnd->format == HAL_PIXEL_FORMAT_EXYNOS_YCrCb_420_SP_M_FULL) {
        if (hnd->fd < 0 || hnd->fd1 < 0 || hnd->stride < static_cast<int>(streamW) ||
            hnd->vstride < static_cast<int>(streamH) || hnd->size <= 0) {
            CAM_LOGE("writeYuv: invalid NV21M geometry fd1=%d stride=%d vstride=%d size=%d",
                     hnd->fd1, hnd->stride, hnd->vstride, hnd->size);
            return false;
        }
        const size_t yStride = static_cast<size_t>(hnd->stride);
        const size_t yVstride = static_cast<size_t>(hnd->vstride);
        const size_t cVstride = ((yVstride / 2) + 7u) & ~size_t(7u);
        if (cVstride == 0 || yStride > SIZE_MAX / cVstride) return false;
        size_t vuPlaneBytes = yStride * cVstride;
        struct stat st1{};
        if (fstat(hnd->fd1, &st1) == 0 && st1.st_size > 0 &&
            static_cast<size_t>(st1.st_size) < vuPlaneBytes) {
            vuPlaneBytes = static_cast<size_t>(st1.st_size);
        }

        // The mapper returns a separate address for each fd.
        void* vaddr[3] = {nullptr, nullptr, nullptr};
        const int rc = gralloc_->lock(gralloc_, handle, GRALLOC_USAGE_SW_WRITE_OFTEN,
                                      0, 0, static_cast<int>(streamW), static_cast<int>(streamH),
                                      vaddr);
        if (rc != 0 || !isValidMappedPtr(vaddr[0]) || !isValidMappedPtr(vaddr[1])) {
            CAM_LOGE("writeYuv: gralloc lock NV21M failed rc=%d", rc);
            if (rc == 0) gralloc_->unlock(gralloc_, handle);
            return false;
        }
        const size_t yPlaneBytes = static_cast<size_t>(hnd->size);
        const bool ok = copyNv21ToNv21M(nv21, nv21Bytes, streamW, streamH,
                                        static_cast<uint8_t*>(vaddr[0]), yPlaneBytes, yStride,
                                        static_cast<uint8_t*>(vaddr[1]), vuPlaneBytes, yStride);
        const int unlockRc = gralloc_->unlock(gralloc_, handle);
        if (unlockRc != 0) {
            CAM_LOGE("writeYuv: gralloc unlock NV21M failed rc=%d", unlockRc);
            return false;
        }
        return ok;
    }

    if (hnd->format == HAL_PIXEL_FORMAT_YCrCb_420_SP ||
        hnd->format == HAL_PIXEL_FORMAT_YV12) {
        if (!gralloc_->lock_ycbcr || hnd->fd < 0 || hnd->size <= 0) {
            CAM_LOGE("writeYuv: invalid flexible YUV handle fmt=0x%x", hnd->format);
            return false;
        }
        android_ycbcr ycbcr{};
        const int rc = gralloc_->lock_ycbcr(gralloc_, handle, GRALLOC_USAGE_SW_WRITE_OFTEN,
                                            0, 0, static_cast<int>(streamW),
                                            static_cast<int>(streamH), &ycbcr);
        if (rc != 0 || !isValidMappedPtr(ycbcr.y) || !isValidMappedPtr(ycbcr.cb) ||
            !isValidMappedPtr(ycbcr.cr)) {
            CAM_LOGE("writeYuv: lock_ycbcr failed rc=%d fmt=0x%x", rc, hnd->format);
            if (rc == 0) gralloc_->unlock(gralloc_, handle);
            return false;
        }
        const auto* base = static_cast<const uint8_t*>(ycbcr.y);
        const size_t totalMapped = static_cast<size_t>(hnd->size);
        const auto* cbPtr = static_cast<const uint8_t*>(ycbcr.cb);
        const auto* crPtr = static_cast<const uint8_t*>(ycbcr.cr);
        if (cbPtr < base || crPtr < base ||
            static_cast<size_t>(cbPtr - base) >= totalMapped ||
            static_cast<size_t>(crPtr - base) >= totalMapped) {
            CAM_LOGE("writeYuv: ycbcr pointers out of mapped bounds");
            gralloc_->unlock(gralloc_, handle);
            return false;
        }
        const size_t cbBytes = totalMapped - static_cast<size_t>(cbPtr - base);
        const size_t crBytes = totalMapped - static_cast<size_t>(crPtr - base);
        const bool ok = copyNv21(
            ConstPlane{nv21, srcYBytes, streamW, 1},
            ConstPlane{nv21 + srcYBytes, srcVuBytes, streamW, 1},
            streamW, streamH,
            Plane{static_cast<uint8_t*>(ycbcr.y), totalMapped, ycbcr.ystride, 1},
            Plane{static_cast<uint8_t*>(ycbcr.cb), cbBytes, ycbcr.cstride, ycbcr.chroma_step},
            Plane{static_cast<uint8_t*>(ycbcr.cr), crBytes, ycbcr.cstride, ycbcr.chroma_step});
        const int unlockRc = gralloc_->unlock(gralloc_, handle);
        if (unlockRc != 0) {
            CAM_LOGE("writeYuv: gralloc unlock YUV failed rc=%d", unlockRc);
            return false;
        }
        return ok;
    }

    CAM_LOGE("writeYuv: unsupported gralloc format 0x%x", hnd->format);
    return false;
}

bool BufferMapper::writeBlob(const void* handlePtr, const uint8_t* jpeg, size_t jpegLen) {
    if (!gralloc_ || !handlePtr || !jpeg || jpegLen < 16) return false;
    const auto handle = static_cast<buffer_handle_t>(handlePtr);
    if (private_handle_t::validate(handle) != 0) {
        CAM_LOGE("writeBlob: invalid gralloc handle");
        return false;
    }

    const auto* hnd = reinterpret_cast<const private_handle_t*>(handle);
    if (hnd->format != HAL_PIXEL_FORMAT_BLOB || hnd->height != 1 ||
        hnd->width <= 0 || hnd->size < hnd->width || hnd->fd < 0 ||
        (hnd->flags & GRALLOC_USAGE_PROTECTED) != 0) {
        CAM_LOGE("writeBlob: invalid BLOB handle fmt=0x%x %dx%d size=%d",
                 hnd->format, hnd->width, hnd->height, hnd->size);
        return false;
    }

    const size_t logicalCapacity = static_cast<size_t>(hnd->width);
    const size_t mappedBytes = static_cast<size_t>(hnd->size);

    void* vaddr[3] = {nullptr, nullptr, nullptr};
    const int rc = gralloc_->lock(gralloc_, handle, GRALLOC_USAGE_SW_WRITE_OFTEN,
                                  0, 0, hnd->width, 1, vaddr);
    if (rc != 0 || !isValidMappedPtr(vaddr[0])) {
        CAM_LOGE("writeBlob: gralloc lock failed rc=%d", rc);
        if (rc == 0) gralloc_->unlock(gralloc_, handle);
        return false;
    }

    const bool ok = writeJpeg(jpeg, jpegLen, static_cast<uint8_t*>(vaddr[0]),
                              mappedBytes, logicalCapacity);
    const int unlockRc = gralloc_->unlock(gralloc_, handle);
    if (unlockRc != 0) {
        CAM_LOGE("writeBlob: gralloc unlock failed rc=%d", unlockRc);
        return false;
    }
    if (!ok) {
        CAM_LOGE("writeBlob: writeJpeg failed len=%zu cap=%zu", jpegLen, logicalCapacity);
    }
    return ok;
}

}  // namespace chagall
