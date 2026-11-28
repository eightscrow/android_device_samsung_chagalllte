#!/bin/bash
#
# Copyright (C) 2018-2021 The LineageOS Project
# Modified for chagalllte.
#
# SPDX-License-Identifier: Apache-2.0
#

set -e

DEVICE=chagalllte
VENDOR=samsung

# Load extract_utils and do some sanity checks
MY_DIR="${BASH_SOURCE%/*}"
if [[ ! -d "${MY_DIR}" ]]; then MY_DIR="${PWD}"; fi

ANDROID_ROOT="${MY_DIR}/../../.."

HELPER="${ANDROID_ROOT}/tools/extract-utils/extract_utils.sh"
if [ ! -f "${HELPER}" ]; then
    echo "Unable to find helper script at ${HELPER}"
    exit 1
fi
source "${HELPER}"

# Default to sanitizing the vendor folder before extraction
CLEAN_VENDOR=true

while [ "${#}" -gt 0 ]; do
    case "${1}" in
        -n | --no-cleanup )
                CLEAN_VENDOR=false
                ;;
        -k | --kang )
                KANG="--kang"
                ;;
        -s | --section )
                SECTION="${2}"; shift
                CLEAN_VENDOR=false
                ;;
        * )
                SRC="${1}"
                ;;
    esac
    shift
done

if [ -z "${SRC}" ]; then
    SRC="adb"
fi

# Initialize the helper
setup_vendor "${DEVICE}" "${VENDOR}" "${ANDROID_ROOT}" false "${CLEAN_VENDOR}"

extract "${MY_DIR}/proprietary-files.txt" "${SRC}" "${KANG}" --section "${SECTION}"

# Fix proprietary blobs
BLOB_ROOT="$ANDROID_ROOT"/vendor/"$VENDOR"/"$DEVICE"/proprietary
patchelf --replace-needed libprotobuf-cpp-full.so libprotobuf-cpp-haxx.so $BLOB_ROOT/vendor/lib/libsec-ril.so
(perl -pi -e "s/\/system\/bin\/gpsd/\/vendor\/bin\/gpsd/g" $BLOB_ROOT/vendor/lib/libsec-ril.so)

# Vendor separation
sed -i "s|system/etc|vendor/etc|g" $BLOB_ROOT/vendor/lib/libfloatingfeature.so
sed -i "s|system/etc|vendor/etc|g" $BLOB_ROOT/vendor/lib/libsec-ril.so
python3 "${MY_DIR}/patch-ril-apn-paths.py" "$BLOB_ROOT/vendor/lib/libsec-ril.so"

# The RIL blobs link the Samsung libril. patch-ril-apn-paths.py checks
# the hash of libsec-ril, so this step comes after it.
"$ANDROID_ROOT"/prebuilts/extract-tools/linux-x86/bin/patchelf-0_9 --replace-needed libril.so libril-samsung.so $BLOB_ROOT/vendor/lib/libsec-ril.so
"$ANDROID_ROOT"/prebuilts/extract-tools/linux-x86/bin/patchelf-0_9 --replace-needed libril.so libril-samsung.so $BLOB_ROOT/vendor/lib/libwrappergps.so

# replace SSLv3_client_method with SSLv23_method
sed -i "s/SSLv3_client_method/SSLv23_method\x00\x00\x00\x00\x00\x00/" $BLOB_ROOT/vendor/bin/gpsd

# The linker has no shim list, so the shims are linked into the blobs:
# libsec-ril needs strdup8to16 and gpsd the old SensorManager API. gpsd
# uses no ICU symbol, and the vendor linker namespace has no ICU library.
"$ANDROID_ROOT"/prebuilts/extract-tools/linux-x86/bin/patchelf-0_9 --add-needed libcutils_shim.so $BLOB_ROOT/vendor/lib/libsec-ril.so
"$ANDROID_ROOT"/prebuilts/extract-tools/linux-x86/bin/patchelf-0_9 --add-needed libshim_gpsd.so --remove-needed libicuuc.so $BLOB_ROOT/vendor/bin/gpsd
# libsec-ril sets the type of mutex attributes it never initialized, which
# can leave a recursive list lock non-recursive; libshim_secril must come
# first among its DT_NEEDED entries to override pthread_mutexattr_settype.
"$ANDROID_ROOT"/prebuilts/extract-tools/linux-x86/bin/patchelf-0_9 --add-needed libshim_secril.so $BLOB_ROOT/vendor/lib/libsec-ril.so

"${MY_DIR}/setup-makefiles.sh"
