// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdint.h>

namespace chagall {
inline int64_t parseLong(const char* text) {
    if (!text || !*text) return -1;
    const bool negative = *text == '-';
    if (negative || *text == '+') ++text;
    if (!*text) return -1;
    const uint64_t limit = static_cast<uint64_t>(INT64_MAX) + (negative ? 1u : 0u);
    uint64_t value = 0;
    for (; *text; ++text) {
        if (*text < '0' || *text > '9') return -1;
        const unsigned digit = static_cast<unsigned>(*text - '0');
        if (value > (limit - digit) / 10) return -1;
        value = value * 10 + digit;
    }
    if (!negative) return static_cast<int64_t>(value);
    if (value == limit) return INT64_MIN;
    return -static_cast<int64_t>(value);
}
}  // namespace chagall
