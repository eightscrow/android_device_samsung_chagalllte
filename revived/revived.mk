#
# SPDX-FileCopyrightText: 2026 eightscrow
# SPDX-License-Identifier: Apache-2.0
#

# Build number, with the unofficial build ID when one is set
PRODUCT_BUILD_PROP_OVERRIDES += \
    BuildDisplayId="LineageOS 24 - Revived by eightscrow ($(BUILD_ID) $(TARGET_BUILD_VARIANT)$(if $(TARGET_UNOFFICIAL_BUILD_ID), $(TARGET_UNOFFICIAL_BUILD_ID)))"

# lineage_chagalllte.mk includes this file before it inherits vendor/lineage,
# so this overlay takes precedence over vendor/lineage/overlay/common.
PRODUCT_PACKAGE_OVERLAYS += \
    device/samsung/chagalllte/revived/overlay
