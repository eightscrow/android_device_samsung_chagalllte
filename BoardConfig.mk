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

# Inherit from chagall-common
include device/samsung/chagall-common/BoardConfigCommon.mk

LOCAL_PATH := device/samsung/chagalllte

# OTA package additions
TARGET_RELEASETOOLS_EXTENSIONS := $(LOCAL_PATH)

# Include path
TARGET_SPECIFIC_HEADER_PATH += $(LOCAL_PATH)/include
$(call soong_config_set,samsungVars,target_specific_header_path,device/samsung/chagalllte/include)

# Assert
TARGET_OTA_ASSERT_DEVICE := chagalllte

# Kernel
TARGET_KERNEL_CONFIG := lineageos_chagalllte_defconfig
# Kernel version string: the builder name, a fixed host name and build
# number, and the commit time of the kernel source. The build system does
# not pass KBUILD_BUILD_USER from the environment to the kernel build.
TARGET_KERNEL_ADDITIONAL_FLAGS += KBUILD_BUILD_USER=$(BUILD_USERNAME)
KERNEL_SOURCE_EPOCH := $(shell git -C $(TARGET_KERNEL_SOURCE) log -1 --format=%ct HEAD)
TARGET_KERNEL_ADDITIONAL_FLAGS += \
    KBUILD_BUILD_HOST=revive \
    KBUILD_BUILD_VERSION=1 \
    KBUILD_BUILD_TIMESTAMP="$(shell LC_ALL=C date -u -d @$(KERNEL_SOURCE_EPOCH) '+%a %b %-d %H:%M:%S UTC %Y')"

# HIDL
DEVICE_MANIFEST_FILE += $(LOCAL_PATH)/manifest.xml
DEVICE_FRAMEWORK_COMPATIBILITY_MATRIX_FILE += $(LOCAL_PATH)/framework_compatibility_matrix.xml

# Partitions
BOARD_BOOTIMAGE_PARTITION_SIZE := 8388608
# The LineageOS recovery does not fit the 10 MiB partition and is not
# installed; this size only lets the build finish. Do not flash recovery.img.
BOARD_RECOVERYIMAGE_PARTITION_SIZE := 16777216
BOARD_SYSTEMIMAGE_PARTITION_SIZE := 2506096640
BOARD_USERDATAIMAGE_PARTITION_SIZE := 12629049344
BOARD_CACHEIMAGE_PARTITION_SIZE := 209715200
BOARD_CACHEIMAGE_FILE_SYSTEM_TYPE := ext4
BOARD_FLASH_BLOCK_SIZE := 4096

# Properties
TARGET_VENDOR_PROP += device/samsung/chagalllte/vendor.prop

# RIL
BOARD_PROVIDES_LIBRIL := true
BOARD_MODEM_TYPE := xmm7260
$(call soong_config_set,samsungVars,modem_type,$(BOARD_MODEM_TYPE))
# The modem is an XMM7160, which takes the older OEM audio path numbers (speaker 0x06)
BOARD_SECRIL_LEGACY_AUDIO_PATH := true
$(call soong_config_set_bool,samsungVars,ril_legacy_gw_signal,true)
# The RIL reports an off-link gateway for the /32 rmnet address
$(call soong_config_set_bool,samsungVars,ril_point_to_point_data,true)
# The RIL leaves out the plus of an international SMSC
$(call soong_config_set_bool,samsungVars,ril_smsc_international_plus,true)
# IRadio 1.0 as slot1-backend, under android.hardware.radio@1.4-service.legacy
$(call soong_config_set_bool,samsungVars,ril_radio_backend_instance,true)

# SELinux
include device/lineage/sepolicy/libperfmgr/sepolicy.mk
BOARD_VENDOR_SEPOLICY_DIRS += $(LOCAL_PATH)/sepolicy/vendor

# Inherit from the proprietary version
include vendor/samsung/chagalllte/BoardConfigVendor.mk
