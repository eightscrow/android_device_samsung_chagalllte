// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstdint>
#include <system/camera_metadata.h>

#include "Hal3Engine.h"
#include "SensorProfile.h"

namespace chagall {

// Caller owns the returned metadata buffer and frees it via free_camera_metadata().
camera_metadata_t* buildStaticMetadata(int cameraId);

// Caller owns the returned metadata buffer and frees it via free_camera_metadata().
camera_metadata_t* buildRequestTemplate(int cameraId, int templateType);

// Validates and parses request settings into outControls and one-shot triggers.
// Returns false if settings is structurally invalid.
bool parseRequestControls(const SensorProfile& profile,
                          const camera_metadata_t* settings,
                          const BackendControls& fallback,
                          BackendControls& outControls,
                          uint8_t& outAfTrigger,
                          uint8_t& outAeTrigger);

// Caller owns the returned metadata buffer and frees it via free_camera_metadata().
camera_metadata_t* buildResultMetadata(const SensorProfile& profile,
                                       const EngineResult& result);

}  // namespace chagall
