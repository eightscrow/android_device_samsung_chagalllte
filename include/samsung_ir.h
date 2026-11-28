/*
 * Copyright (C) 2016 The CyanogenMod Project
 *               2020-2022 The LineageOS Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <aidl/android/hardware/ir/ConsumerIrFreqRange.h>

#include <vector>

using aidl::android::hardware::ir::ConsumerIrFreqRange;

#define IR_PATH "/sys/class/sec/sec_ir/ir_send"

// Write the pattern in microseconds instead of carrier pulses
#define MS_IR_SIGNAL

static const std::vector<ConsumerIrFreqRange> consumerirFreqs = {
    {.minHz = 30000, .maxHz = 30000},
    {.minHz = 33000, .maxHz = 33000},
    {.minHz = 36000, .maxHz = 36000},
    {.minHz = 38000, .maxHz = 38000},
    {.minHz = 40000, .maxHz = 40000},
    {.minHz = 56000, .maxHz = 56000},
};
