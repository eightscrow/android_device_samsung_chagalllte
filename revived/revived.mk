#
# SPDX-FileCopyrightText: 2026 eightscrow
# SPDX-License-Identifier: Apache-2.0
#

# lineage_chagalllte.mk includes this file before it inherits vendor/lineage,
# so this overlay takes precedence over vendor/lineage/overlay/common.
PRODUCT_PACKAGE_OVERLAYS += \
    device/samsung/chagalllte/revived/overlay
