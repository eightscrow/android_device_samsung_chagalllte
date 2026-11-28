#
# SPDX-FileCopyrightText: 2026 eightscrow
# SPDX-License-Identifier: Apache-2.0
#
# The GApps flavor (CHAGALLLTE_WITH_GAPPS=true): a minimal Google set
# from vendor/gapps (MindTheGapps). lineage_chagalllte.mk includes this
# file before it inherits the LineageOS config, which expands the
# version name.

TARGET_UNOFFICIAL_BUILD_ID := GApps

PRODUCT_SOONG_NAMESPACES += \
    device/samsung/chagalllte/gapps \
    vendor/gapps/arm \
    vendor/gapps/common

# Play services, its framework, the Play Store, account sync
PRODUCT_PACKAGES += \
    ChagallGmsCore \
    chagall_gms_preinstalled_packages \
    chagall_gms_privapp_allowlist \
    GoogleCalendarSyncAdapter \
    GoogleContactsSyncAdapter \
    GoogleServicesFramework \
    Phonesky

# Permissions, sysconfig, the Google build features, the GMS version
# property, Google backup default
PRODUCT_PACKAGES += \
    default-permissions-google.xml \
    gapps.rc \
    GmsSettingsProviderOverlay \
    google-hiddenapi-package-allowlist.xml \
    google.xml \
    privapp-permissions-google-product.xml \
    privapp-permissions-google-system_ext.xml \
    sysconfig-mtg.xml
