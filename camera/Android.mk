# SPDX-FileCopyrightText: 2026 eightscrow
# SPDX-License-Identifier: Apache-2.0

ifeq ($(TARGET_DEVICE),chagalllte)
chagall_camera_path := $(call my-dir)

LOCAL_PATH := frameworks/av/camera
include $(CLEAR_VARS)
LOCAL_MODULE := libchagall_parameter_base
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := 32
LOCAL_SRC_FILES := CameraParameters.cpp
LOCAL_C_INCLUDES := frameworks/av/camera/include
LOCAL_HEADER_LIBRARIES := libsystem_headers
LOCAL_SHARED_LIBRARIES := libutils liblog
include $(BUILD_STATIC_LIBRARY)

LOCAL_PATH := $(chagall_camera_path)
include $(CLEAR_VARS)
LOCAL_MODULE := libchagall_camera_compat
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := 32
LOCAL_SRC_FILES := Parameters.cpp Compat.cpp
LOCAL_C_INCLUDES := frameworks/av/camera/include
LOCAL_CFLAGS := -Wall -Wextra -Werror -fvisibility=default
LOCAL_WHOLE_STATIC_LIBRARIES := libchagall_parameter_base
LOCAL_SHARED_LIBRARIES := libutils liblog
include $(BUILD_SHARED_LIBRARY)

# Redirect dependencies on copies to preserve the stock inputs.
ifeq ($(CHAGALL_CAMERA_COMPAT_BLOBS),true)
CHAGALL_CAMERA_PATCHED_DIR := $(TARGET_OUT_INTERMEDIATES)/CHAGALL_CAMERA_BLOBS
CHAGALL_CAMERA_PATCHELF := prebuilts/extract-tools/linux-x86/bin/patchelf-0_18
CHAGALL_VENDOR_CAM_SRC := vendor/samsung/universal5420-common/proprietary/vendor/lib/libexynoscamera.so
CHAGALL_VENDOR_VDIS_SRC := vendor/samsung/universal5420-common/proprietary/vendor/lib/libvdis.so

$(CHAGALL_CAMERA_PATCHED_DIR)/libexynoscamera.so: $(CHAGALL_VENDOR_CAM_SRC) $(CHAGALL_CAMERA_PATCHELF)
	@mkdir -p $(dir $@)
	printf '%s  %s\n' 19c3006e87fa5f68c9515a15ae88bf8dcb1536833429d8a4e166bbafe1ff445b $< | sha256sum -c -
	cp -f $< $@.tmp
	chmod 644 $@.tmp
	$(CHAGALL_CAMERA_PATCHELF) \
		--remove-needed libpower.so \
		--replace-needed libcamera_client.so libchagall_camera_compat.so \
		$@.tmp
	mv $@.tmp $@

$(CHAGALL_CAMERA_PATCHED_DIR)/libvdis.so: $(CHAGALL_VENDOR_VDIS_SRC) $(CHAGALL_CAMERA_PATCHELF)
	@mkdir -p $(dir $@)
	printf '%s  %s\n' c92503dafbffd36e9a09d69caddeffc52bfea1513874b0feac5ac9bb6c30d5d9 $< | sha256sum -c -
	cp -f $< $@.tmp
	chmod 644 $@.tmp
	$(CHAGALL_CAMERA_PATCHELF) \
		--remove-needed libstdc++.so \
		--replace-needed libandroid.so libchagall_camera_compat.so \
		$@.tmp
	mv $@.tmp $@

include $(CLEAR_VARS)
LOCAL_MODULE := libvdis
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := 32
LOCAL_MODULE_CLASS := SHARED_LIBRARIES
LOCAL_MODULE_SUFFIX := .so
LOCAL_STRIP_MODULE := false
LOCAL_CHECK_ELF_FILES := false
LOCAL_PREBUILT_MODULE_FILE := $(CHAGALL_CAMERA_PATCHED_DIR)/libvdis.so
LOCAL_REQUIRED_MODULES := libchagall_camera_compat
include $(BUILD_PREBUILT)

include $(CLEAR_VARS)
LOCAL_MODULE := libexynoscamera
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := 32
LOCAL_MODULE_CLASS := SHARED_LIBRARIES
LOCAL_MODULE_SUFFIX := .so
LOCAL_STRIP_MODULE := false
LOCAL_CHECK_ELF_FILES := false
LOCAL_PREBUILT_MODULE_FILE := $(CHAGALL_CAMERA_PATCHED_DIR)/libexynoscamera.so
LOCAL_REQUIRED_MODULES := libchagall_camera_compat libhwjpeg libvdis
include $(BUILD_PREBUILT)
endif

include $(CLEAR_VARS)
LOCAL_MODULE := camera.exynos5
LOCAL_VENDOR_MODULE := true
LOCAL_MULTILIB := 32
LOCAL_MODULE_RELATIVE_PATH := hw
LOCAL_SRC_FILES := \
	BufferMapper.cpp \
	Camera3Device.cpp \
	CameraModule.cpp \
	ExynosBackend.cpp \
	Hal3Engine.cpp \
	Metadata.cpp
LOCAL_C_INCLUDES := \
	hardware/samsung/aidl/camera/libhardware_headers/include \
	frameworks/av/camera/include \
	hardware/samsung_slsi/exynos/include \
	system/media/camera/include
LOCAL_HEADER_LIBRARIES := \
	libhardware_headers.camera3_samsung \
	libhardware_headers \
	libion_headers \
	libsystem_headers
LOCAL_SHARED_LIBRARIES := \
	libcamera_metadata \
	libchagall_camera_compat \
	libdl \
	libhardware \
	libion_exynos \
	liblog \
	libutils
LOCAL_REQUIRED_MODULES := \
	libchagall_camera_compat \
	libexynoscamera \
	libhwjpeg \
	libvdis
LOCAL_CPPFLAGS := -std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti
include $(BUILD_SHARED_LIBRARY)
endif
