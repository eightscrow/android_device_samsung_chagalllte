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

# Audio
PRODUCT_PROPERTY_OVERRIDES += \
    ro.config.vc_call_vol_steps=7

# Power
PRODUCT_PROPERTY_OVERRIDES += \
    vendor.powerhal.disp.idle_support=false \
    vendor.powerhal.interaction.min=1200 \
    vendor.powerhal.interaction.max=2500

# Radio
PRODUCT_PROPERTY_OVERRIDES += \
    telephony.lteOnCdmaDevice=0 \
    keyguard.no_require_sim=true \
    vendor.rild.libpath=/vendor/lib/libsec-ril.so \
    ro.telephony.default_network=9 \
    ro.telephony.mms_data_profile=5

# SurfaceFlinger
PRODUCT_SYSTEM_PROPERTIES += \
    persist.sys.enable_sf_hwc_backpressure=false

# WindowManager Shell
PRODUCT_SYSTEM_PROPERTIES += \
    ro.sys.shell.edge_extension=false

# Launcher
PRODUCT_SYSTEM_PROPERTIES += \
    ro.sys.launcher.simple_home_animation=true

# System server statistics
PRODUCT_SYSTEM_PROPERTIES += \
    debug.sys.looper_stats_enabled=false \
    persist.sys.binder_calls_detailed_tracking=0
