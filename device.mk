#
# Copyright (C) 2018 The LineageOS Project
# Modified for chagalllte.
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

LOCAL_PATH := device/samsung/chagalllte

DEVICE_PACKAGE_OVERLAYS += $(LOCAL_PATH)/overlay

# Compile all of Settings, not only its profile
PRODUCT_DEXPREOPT_SPEED_APPS += \
    Settings

# GPS
PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/gps/gps.xml:$(TARGET_COPY_OUT_VENDOR)/etc/gps.xml

# IR
PRODUCT_PACKAGES += \
    android.hardware.ir-service.samsung

PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.consumerir.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.consumerir.xml

# Permissions
PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.telephony.gsm.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.telephony.gsm.xml

# Ramdisk
PRODUCT_PACKAGES += \
    init.baseband.rc \
    init.target.rc

# Power
PRODUCT_PACKAGES += \
    android.hardware.power-service.lineage-libperfmgr

PRODUCT_COPY_FILES += \
    $(LOCAL_PATH)/configs/power/powerhint.json:$(TARGET_COPY_OUT_VENDOR)/etc/powerhint.json

PRODUCT_SOONG_NAMESPACES += \
    hardware/google/pixel/power-libperfmgr \
    hardware/lineage/interfaces/power-libperfmgr

# Radio
PRODUCT_PACKAGES += \
    libnetutils.vendor \
    libsqlite.vendor \
    libxml2 \
    rild-samsung \
    libril-samsung \
    android.hardware.radio@1.0 \
    android.hardware.radio@1.4-service.legacy \
    android.hardware.radio.deprecated@1.0

# Shims
PRODUCT_PACKAGES += \
    libcutils_shim.vendor \
    libshim_gpsd \
    libshim_secril

# Vendor security patch level
PRODUCT_PROPERTY_OVERRIDES += \
    ro.lineage.build.vendor_security_patch=2016-07-01

# System properties
-include $(LOCAL_PATH)/system_prop.mk

# Camera
PRODUCT_NO_CAMERA := false
CHAGALL_CAMERA_COMPAT_BLOBS := true

# Inherit from chagall-common
$(call inherit-product, device/samsung/chagall-common/device-common.mk)

# call the proprietary setup
$(call inherit-product, vendor/samsung/chagalllte/chagalllte-vendor.mk)

PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.camera.autofocus.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.autofocus.xml \
    frameworks/native/data/etc/android.hardware.camera.front.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.hardware.camera.front.xml

PRODUCT_PACKAGES += \
    android.hardware.camera.provider-service_32.samsung \
    camera.exynos5 \
    libchagall_camera_compat \
    libexynoscamera \
    libhwjpeg \
    libvdis
