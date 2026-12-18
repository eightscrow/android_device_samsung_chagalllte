// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace chagall {

struct Plane {
    uint8_t* data;
    size_t bytes;
    size_t stride;
    size_t step;
};

struct ConstPlane {
    const uint8_t* data;
    size_t bytes;
    size_t stride;
    size_t step;
};

inline bool planeFits(size_t width, size_t height, size_t stride, size_t step, size_t bytes) {
    if (!width || !height || !stride || !step) return false;
    if (width - 1 > (SIZE_MAX - 1) / step) return false;
    const size_t rowSpan = (width - 1) * step + 1;
    if (stride < rowSpan) return false;
    if (height - 1 > (SIZE_MAX - rowSpan) / stride) return false;
    return (height - 1) * stride + rowSpan <= bytes;
}

inline bool copyNv21(ConstPlane srcY, ConstPlane srcVu, size_t width, size_t height,
                     Plane dstY, Plane dstCb, Plane dstCr) {
    if (!width || !height || (width & 1) || (height & 1)) return false;
    if (!srcY.data || !srcVu.data || !dstY.data || !dstCb.data || !dstCr.data) return false;
    if (srcY.step != 1 || srcVu.step != 1 || dstY.step != 1) return false;
    if (dstCb.step < 1 || dstCb.step > 2 || dstCr.step != dstCb.step) return false;

    const size_t halfW = width / 2;
    const size_t halfH = height / 2;
    if (!planeFits(width, height, srcY.stride, 1, srcY.bytes) ||
        !planeFits(width, halfH, srcVu.stride, 1, srcVu.bytes) ||
        !planeFits(width, height, dstY.stride, 1, dstY.bytes) ||
        !planeFits(halfW, halfH, dstCb.stride, dstCb.step, dstCb.bytes) ||
        !planeFits(halfW, halfH, dstCr.stride, dstCr.step, dstCr.bytes)) {
        return false;
    }

    for (size_t row = 0; row < height; ++row) {
        std::memcpy(dstY.data + row * dstY.stride, srcY.data + row * srcY.stride, width);
    }

    const bool contiguousNv21 = (dstCb.step == 2 && dstCr.step == 2 &&
                                 dstCr.stride == dstCb.stride &&
                                 dstCb.data == dstCr.data + 1);
    for (size_t row = 0; row < halfH; ++row) {
        const uint8_t* src = srcVu.data + row * srcVu.stride;
        if (contiguousNv21) {
            std::memcpy(dstCr.data + row * dstCr.stride, src, width);
        } else {
            uint8_t* cb = dstCb.data + row * dstCb.stride;
            uint8_t* cr = dstCr.data + row * dstCr.stride;
            for (size_t col = 0; col < halfW; ++col) {
                cr[col * dstCr.step] = src[2 * col];
                cb[col * dstCb.step] = src[2 * col + 1];
            }
        }
    }
    return true;
}

inline bool copyNv21ToNv21M(const uint8_t* srcNv21, size_t srcBytes, size_t width, size_t height,
                            uint8_t* dstY, size_t dstYBytes, size_t dstYStride,
                            uint8_t* dstVu, size_t dstVuBytes, size_t dstVuStride) {
    if (!srcNv21 || !dstY || !dstVu || !width || !height || (width & 1) || (height & 1)) {
        return false;
    }
    if (width > SIZE_MAX / height) return false;
    const size_t yLen = width * height;
    const size_t uvLen = yLen / 2;
    if (yLen > SIZE_MAX - uvLen || srcBytes < yLen + uvLen) return false;

    const size_t halfH = height / 2;
    if (!planeFits(width, height, dstYStride, 1, dstYBytes) ||
        !planeFits(width, halfH, dstVuStride, 1, dstVuBytes)) {
        return false;
    }

    for (size_t row = 0; row < height; ++row) {
        std::memcpy(dstY + row * dstYStride, srcNv21 + row * width, width);
    }
    const uint8_t* srcVu = srcNv21 + yLen;
    for (size_t row = 0; row < halfH; ++row) {
        std::memcpy(dstVu + row * dstVuStride, srcVu + row * width, width);
    }
    return true;
}

// Center-crops NV21 to match the target aspect ratio on even pixel boundaries,
// then scales with nearest-neighbor sampling.
inline bool scaleNv21(const uint8_t* src, size_t srcBytes, size_t srcW, size_t srcH,
                      uint8_t* dst, size_t dstBytes, size_t dstW, size_t dstH) {
    if (!src || !dst || !srcW || !srcH || !dstW || !dstH) return false;
    if ((srcW & 1) || (srcH & 1) || (dstW & 1) || (dstH & 1)) return false;
    if (srcW > SIZE_MAX / srcH || dstW > SIZE_MAX / dstH) return false;

    const size_t srcY = srcW * srcH;
    const size_t dstY = dstW * dstH;
    if (srcY > SIZE_MAX - srcY / 2 || dstY > SIZE_MAX - dstY / 2) return false;
    const size_t srcTotal = srcY + srcY / 2;
    const size_t dstTotal = dstY + dstY / 2;
    if (srcBytes < srcTotal || dstBytes < dstTotal) return false;

    if (srcW == dstW && srcH == dstH) {
        std::memcpy(dst, src, dstTotal);
        return true;
    }

    size_t cropW = srcW;
    size_t cropH = srcH;
    const uint64_t srcRatioLhs = static_cast<uint64_t>(srcW) * dstH;
    const uint64_t dstRatioRhs = static_cast<uint64_t>(dstW) * srcH;
    if (srcRatioLhs > dstRatioRhs) {
        cropW = static_cast<size_t>((static_cast<uint64_t>(srcH) * dstW) / dstH) & ~size_t(1u);
        if (cropW < 2) cropW = 2;
        if (cropW > srcW) cropW = srcW;
    } else if (srcRatioLhs < dstRatioRhs) {
        cropH = static_cast<size_t>((static_cast<uint64_t>(srcW) * dstH) / dstW) & ~size_t(1u);
        if (cropH < 2) cropH = 2;
        if (cropH > srcH) cropH = srcH;
    }
    const size_t cropX = ((srcW - cropW) / 2u) & ~size_t(1u);
    const size_t cropY = ((srcH - cropH) / 2u) & ~size_t(1u);

    for (size_t y = 0; y < dstH; ++y) {
        const size_t sy = cropY + static_cast<size_t>((static_cast<uint64_t>(y) * cropH) / dstH);
        const uint8_t* sRow = src + sy * srcW;
        uint8_t* dRow = dst + y * dstW;
        for (size_t x = 0; x < dstW; ++x) {
            const size_t sx = cropX + static_cast<size_t>((static_cast<uint64_t>(x) * cropW) / dstW);
            dRow[x] = sRow[sx];
        }
    }

    const size_t cropHalfX = cropX / 2;
    const size_t cropHalfY = cropY / 2;
    const size_t cropHalfW = cropW / 2;
    const size_t cropHalfH = cropH / 2;
    const size_t dstHalfW = dstW / 2;
    const size_t dstHalfH = dstH / 2;
    const uint8_t* srcVu = src + srcY;
    uint8_t* dstVu = dst + dstY;

    for (size_t y = 0; y < dstHalfH; ++y) {
        const size_t sy = cropHalfY +
                          static_cast<size_t>((static_cast<uint64_t>(y) * cropHalfH) / dstHalfH);
        const uint8_t* sRow = srcVu + sy * srcW;
        uint8_t* dRow = dstVu + y * dstW;
        for (size_t x = 0; x < dstHalfW; ++x) {
            const size_t sx = cropHalfX +
                              static_cast<size_t>((static_cast<uint64_t>(x) * cropHalfW) / dstHalfW);
            dRow[2 * x] = sRow[2 * sx];
            dRow[2 * x + 1] = sRow[2 * sx + 1];
        }
    }
    return true;
}

// Validates JPEG framing (SOI, bounded marker segments, SOF dimensions, SOS, EOI)
// and strips up to 4 trailing NUL alignment bytes emitted by hardware encoders.
inline bool validateJpegPayload(const uint8_t* jpeg, size_t jpegLen,
                                uint32_t expectedW, uint32_t expectedH,
                                size_t& outTrimmedLen) {
    outTrimmedLen = 0;
    if (!jpeg || jpegLen < 16 || jpegLen > UINT32_MAX) return false;

    size_t trimmedLen = jpegLen;
    size_t nulTrim = 0;
    while (trimmedLen > 4 && nulTrim < 4 && jpeg[trimmedLen - 1] == 0x00) {
        --trimmedLen;
        ++nulTrim;
    }
    if (trimmedLen < 16) return false;
    if (jpeg[0] != 0xff || jpeg[1] != 0xd8 ||
        jpeg[trimmedLen - 2] != 0xff || jpeg[trimmedLen - 1] != 0xd9) {
        return false;
    }

    bool sawSof = false;
    bool sawSos = false;
    uint32_t sofW = 0;
    uint32_t sofH = 0;
    size_t pos = 2;
    const size_t limit = trimmedLen - 2;

    while (pos < limit) {
        if (jpeg[pos] != 0xff) return false;
        while (pos < limit && jpeg[pos] == 0xff) ++pos;
        if (pos >= limit) break;
        const uint8_t marker = jpeg[pos++];

        if (marker == 0x00) return false;
        if (marker == 0xd9) break;
        if (marker == 0xd8 || marker == 0x01 || (marker >= 0xd0 && marker <= 0xd7)) {
            continue;
        }
        if (pos + 2 > limit) return false;
        const size_t segLen = (static_cast<size_t>(jpeg[pos]) << 8) | jpeg[pos + 1];
        if (segLen < 2 || pos + segLen > limit) return false;

        if (marker == 0xda) {
            if (pos + segLen >= limit) return false;
            sawSos = true;
            break;
        }
        const bool isSof = (marker >= 0xc0 && marker <= 0xcf &&
                            marker != 0xc4 && marker != 0xc8 && marker != 0xcc);
        if (isSof) {
            if (segLen < 8) return false;
            sofH = (static_cast<uint32_t>(jpeg[pos + 3]) << 8) | jpeg[pos + 4];
            sofW = (static_cast<uint32_t>(jpeg[pos + 5]) << 8) | jpeg[pos + 6];
            if (sofW == 0 || sofH == 0) return false;
            sawSof = true;
        }
        pos += segLen;
    }

    if (!sawSof || !sawSos) return false;
    if (expectedW > 0 && expectedH > 0) {
        const bool matchDirect = (sofW == expectedW && sofH == expectedH);
        const bool matchRotated = (sofW == expectedH && sofH == expectedW);
        if (!matchDirect && !matchRotated) return false;
    }

    outTrimmedLen = trimmedLen;
    return true;
}

// Write the framed JPEG at offset zero and the 8-byte HAL3 trailer at logicalCapacity - 8.
inline bool writeJpeg(const uint8_t* jpeg, size_t jpegLen,
                      uint8_t* dst, size_t mappedBytes, size_t logicalCapacity) {
    constexpr size_t kTrailerBytes = 8;
    if (!jpeg || !dst || logicalCapacity < kTrailerBytes || mappedBytes < logicalCapacity) {
        return false;
    }
    size_t trimmedLen = 0;
    if (!validateJpegPayload(jpeg, jpegLen, 0, 0, trimmedLen)) {
        return false;
    }
    if (trimmedLen > logicalCapacity - kTrailerBytes) return false;

    std::memcpy(dst, jpeg, trimmedLen);
    uint8_t* trailer = dst + (logicalCapacity - kTrailerBytes);
    const uint16_t id = 0x00ff;
    const uint16_t pad = 0;
    const uint32_t size = static_cast<uint32_t>(trimmedLen);
    std::memcpy(trailer + 0, &id, sizeof(id));
    std::memcpy(trailer + 2, &pad, sizeof(pad));
    std::memcpy(trailer + 4, &size, sizeof(size));
    return true;
}

}  // namespace chagall
