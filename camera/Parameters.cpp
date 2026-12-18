// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#include "Decimal.h"
#include <camera/CameraParameters.h>
#include <utils/RefBase.h>

static_assert(sizeof(void*) == 4);
static_assert(sizeof(android::CameraParameters) == 24);
static_assert(sizeof(android::String8) == 4);
static_assert(sizeof(android::VectorImpl) == 20);
static_assert(sizeof(android::RefBase) == 8);

// The stock reader passes a CameraParameters receiver in r0 and the key in r1.
extern "C" int64_t readParameter(const android::CameraParameters* params, const char* key)
        __asm__("_ZNK7android16CameraParameters8getInt64EPKc");
extern "C" int64_t readParameter(const android::CameraParameters* params, const char* key) {
    return params && key ? chagall::parseLong(params->get(key)) : -1;
}

#define PARAMETER(name, symbol, value) \
    extern "C" const char name[] __asm__("_ZN7android16CameraParameters" symbol "E"); \
    const char name[] = value

PARAMETER(isoAuto, "8ISO_AUTO", "auto");
PARAMETER(iso100, "7ISO_100", "100");
PARAMETER(iso200, "7ISO_200", "200");
PARAMETER(iso400, "7ISO_400", "400");
PARAMETER(iso800, "7ISO_800", "800");
PARAMETER(city, "10KEY_CITYID", "contextualtag-cityid");
PARAMETER(weather, "11KEY_WEATHER", "weather");
