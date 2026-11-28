# Build patches

Apply from the Android source root after syncing these revisions:

| Project | Source | Revision |
| --- | --- | --- |
| art | LineageOS/android_art | 747707d6ce1c145f2249f120c692e0aeb2b8a257 |
| bootable/deprecated-ota | LineageOS/android_bootable_deprecated-ota | a60893a68b92701ff76b366c44910915c5f1fed4 |
| build/make | LineageOS/android_build | 90d006387398ae6899145e6531a304500cfa0f70 |
| build/soong | LineageOS/android_build_soong | 9e72ec23b268f6f32465968f541fe71495307a10 |
| frameworks/av | LineageOS/android_frameworks_av | e9b94b960f50279c64a227a2199840d969ff6626 |

```sh
git -C art apply ../device/samsung/chagalllte/patches/art/0001-art-Conditionally-remove-version-check-for-memfd_cre.patch
git -C bootable/deprecated-ota apply ../../device/samsung/chagalllte/patches/bootable_deprecated-ota/0001-updater-Emulate-MADV_WIPEONFORK-where-the-kernel-lac.patch
git -C build/make apply ../../device/samsung/chagalllte/patches/build_make/0001-build-Squash-of-allowing-a-device-to-generically-def.patch
git -C build/soong apply ../../device/samsung/chagalllte/patches/build_soong/0001-gen_build_prop-Let-devices-set-the-displayed-build-n.patch
git -C frameworks/av apply ../../device/samsung/chagalllte/patches/frameworks_av/0001-codec2-Read-the-ION-usage-properties-outside-the-APE.patch
```

Do not reapply patches already present in the source tree.

## Other sources

| Project | Source | Revision |
| --- | --- | --- |
| prebuilts/gcc/linux-x86/arm/arm-linux-androideabi-4.9 | LineageOS/android_prebuilts_gcc_linux-x86_arm_arm-linux-androideabi-4.9 | 111258a10e017f067b27e6cfcea7619d753f3309 |
| hardware/samsung_slsi/exynos5 | LineageOS/android_hardware_samsung_slsi_exynos5 | 491b09afe341b9ed33d2489608c8d3c570c179ce |
| device/samsung_slsi/sepolicy | LineageOS/android_device_samsung_slsi_sepolicy | 224e135300fbb07ee12968cc57ad053a267e3ce4 |
| prebuilts/vndk/v29 | AOSP platform/prebuilts/vndk/v29 | 2e659f04a7cde964415c82dd7507610769165408 |
| vendor/gapps | MindTheGapps/vendor_gapps | 822ff6a805533792ae43a9c3f2a159222da22a6f |
