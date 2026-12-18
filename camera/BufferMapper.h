// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <hardware/gralloc.h>
#include <vector>

#include "IBackend.h"

namespace chagall {

class BufferMapper final : public IBufferWriter {
public:
    BufferMapper();
    ~BufferMapper() override = default;

    bool init();

    bool writeYuv(const void* handle, uint32_t streamW, uint32_t streamH, int streamFmt,
                  const uint8_t* srcNv21, size_t srcBytes,
                  uint32_t srcW, uint32_t srcH) override;
    bool writeBlob(const void* handle, const uint8_t* jpeg, size_t jpegLen) override;

private:
    const gralloc_module_t* gralloc_ = nullptr;
    std::vector<uint8_t> scaleScratch_;
};

}  // namespace chagall
