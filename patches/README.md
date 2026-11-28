# Build patches

Apply from the Android source root after syncing these revisions:

| Project | Source | Revision |
| --- | --- | --- |
| art | LineageOS/android_art | 747707d6ce1c145f2249f120c692e0aeb2b8a257 |
| bootable/deprecated-ota | LineageOS/android_bootable_deprecated-ota | a60893a68b92701ff76b366c44910915c5f1fed4 |
| build/make | LineageOS/android_build | 90d006387398ae6899145e6531a304500cfa0f70 |
| build/soong | LineageOS/android_build_soong | 9e72ec23b268f6f32465968f541fe71495307a10 |
| frameworks/av | LineageOS/android_frameworks_av | e9b94b960f50279c64a227a2199840d969ff6626 |
| frameworks/base | LineageOS/android_frameworks_base | d0a4045e5cac94152a46414201e21127eb1a5295 |
| frameworks/native | LineageOS/android_frameworks_native | a96adf2c6e62dbb22299cd83bbb9ea4bc569e985 |
| frameworks/opt/telephony | LineageOS/android_frameworks_opt_telephony | 3e3411c08a55b32f42dd5d7cbcd10bc33c12f705 |
| hardware/lineage/interfaces | LineageOS/android_hardware_lineage_interfaces | 4f6225db0d3c8cda1f59641fe0d7e53bd5e6449a |
| hardware/samsung_slsi/exynos | LineageOS/android_hardware_samsung_slsi_exynos | fb9857c5aa8923cc043b8f8a91bd24339c4bf528 |
| hardware/samsung_slsi/exynos5420 | exynos5420/android_hardware_samsung_slsi_exynos5420 | 3058e274d99531967f68eaa1f2569616db518e3e |
| hardware/samsung_slsi/openmax | LineageOS/android_hardware_samsung_slsi_openmax | b892486ae1af02c321fdb76dec38715f53f06905 |
| packages/apps/Launcher3 | LineageOS/android_packages_apps_Launcher3 | 3e0e4f1955992788768547ae2c4115537bc957a6 |
| packages/apps/Settings | LineageOS/android_packages_apps_Settings | 880d6688528d0534075501a1bcc31750765ca2a8 |
| packages/apps/SetupWizard | LineageOS/android_packages_apps_SetupWizard | 1d158e23847b5d9f9523ce6cfc51df2b0c54f6cd |
| packages/apps/Updater | LineageOS/android_packages_apps_Updater | 1445c6104ffb33123d4e449a60e3c054ed5a9ee0 |
| packages/apps/WallpaperPicker2 | LineageOS/android_packages_apps_WallpaperPicker2 | faf11f2e8e1e36b07e3163831d34190ab7187265 |
| packages/modules/Connectivity | LineageOS/android_packages_modules_Connectivity | 7c04d866538e6f689823b769fb5c1e614ca0e295 |
| packages/modules/DnsResolver | platform/packages/modules/DnsResolver | 0aeaf9d222ec761b9e0443a01c7a06590b9d1b4f |
| system/core | LineageOS/android_system_core | 65d661b1a536701e8b118be4e9728d7b5ca727c9 |
| system/libhwbinder | platform/system/libhwbinder | 2f5282448223b97c541181a5b94a05c2ac17ff17 |
| system/memory/libmeminfo | platform/system/memory/libmeminfo | d59c960b1fb93377bf68664918031ea5fe709f89 |
| system/memory/lmkd | platform/system/memory/lmkd | c3601e823bd07c9c190f67e2f9bc7486e4978328 |
| system/netd | LineageOS/android_system_netd | fb7e47052620fd1139522e2b3d1343c8680f7c0f |
| system/vold | LineageOS/android_system_vold | 11d8982f824d52e8122c7aa732207ba66b8f23c8 |
| vendor/samsung/chagall-common | exynos5420/android_vendor_samsung_chagall-common | 3ef6a550213d915356d3fb25cf0560f5d5c87d3d |
| vendor/samsung/chagalllte | exynos5420/android_vendor_samsung_chagalllte | 3aaa29681a586be8e5150959bf7f8cb56eaaced3 |
| vendor/samsung/universal5420-common | exynos5420/android_vendor_samsung_universal5420-common | 8f5241f7637477d3ecae65c67b9315d343257fad |

```sh
git -C art apply ../device/samsung/chagalllte/patches/art/0001-art-Conditionally-remove-version-check-for-memfd_cre.patch
git -C bootable/deprecated-ota apply ../../device/samsung/chagalllte/patches/bootable_deprecated-ota/0001-updater-Emulate-MADV_WIPEONFORK-where-the-kernel-lac.patch
git -C build/make apply ../../device/samsung/chagalllte/patches/build_make/0001-build-Squash-of-allowing-a-device-to-generically-def.patch
git -C build/soong apply ../../device/samsung/chagalllte/patches/build_soong/0001-gen_build_prop-Let-devices-set-the-displayed-build-n.patch
git -C frameworks/av apply ../../device/samsung/chagalllte/patches/frameworks_av/0001-codec2-Read-the-ION-usage-properties-outside-the-APE.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0001-CpuMonitorService-Don-t-report-a-WTF-when-CPU-stats-.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0002-hwui-Return-null-from-Bitmap.copy-on-a-failed-readba.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0003-PinnerService-Map-only-the-pinned-part-of-a-file.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0004-Keyguard-Allow-devices-to-skip-the-empty-SIM-attempt.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0005-wm-Optionally-start-the-launch-power-mode-on-activit.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0006-core-Add-a-config-to-read-a-swapped-SIM-by-restartin.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0007-Shell-Allow-skipping-the-edge-extension-of-transitio.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0008-power-Schedule-the-button-backlight-timeout-for-the-.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0009-InputSettingsObserver-Handle-a-change-of-an-unregist.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0010-Not-all-kernel-support-splicing-pipes-or-is-it-socke.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0011-SystemUI-Draw-the-image-wallpaper-into-a-display-siz.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0012-VerityUtils-Skip-fs-verity-calls-where-it-is-unsuppo.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0013-hwui-Do-not-log-a-missing-statx-as-a-font-error.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0014-CachedAppOptimizer-Disable-compaction-without-pidfd-.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0015-SystemUI-Drop-the-cached-wallpaper-colors-when-the-b.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0016-AppWidgetManager-Deliver-updates-while-the-configura.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0017-CpuTimeInStateCollector-Fall-back-to-proc-uid_time_i.patch
git -C frameworks/base apply ../../device/samsung/chagalllte/patches/frameworks_base/0018-KeyguardUpdateMonitor-Honor-a-fingerprint-lockout-fo.patch
git -C frameworks/native apply ../../device/samsung/chagalllte/patches/frameworks_native/0001-libbinder-make-threadpool-shrinking-non-fatal.patch
git -C frameworks/native apply ../../device/samsung/chagalllte/patches/frameworks_native/0002-SurfaceFlinger-Disable-SF-HWC-backpressure.patch
git -C frameworks/native apply ../../device/samsung/chagalllte/patches/frameworks_native/0003-dumpstate-Fall-back-to-waitpid-polling-without-pidfd.patch
git -C frameworks/native apply ../../device/samsung/chagalllte/patches/frameworks_native/0004-installd-Fall-back-to-read-and-write-when-copy_file_.patch
git -C frameworks/opt/telephony apply ../../../device/samsung/chagalllte/patches/frameworks_opt_telephony/0001-DataProfileManager-Reload-data-profiles-when-the-SIM.patch
git -C frameworks/opt/telephony apply ../../../device/samsung/chagalllte/patches/frameworks_opt_telephony/0002-PhoneSwitcher-Publish-the-data-subscription-on-singl.patch
git -C frameworks/opt/telephony apply ../../../device/samsung/chagalllte/patches/frameworks_opt_telephony/0003-UiccSlot-Offer-a-radio-restart-after-a-SIM-swap-when.patch
git -C frameworks/opt/telephony apply ../../../device/samsung/chagalllte/patches/frameworks_opt_telephony/0004-RadioResponse-Treat-a-blank-IRadio-1.4-ICCID-as-unkn.patch
git -C hardware/lineage/interfaces apply ../../../device/samsung/chagalllte/patches/hardware_lineage_interfaces/0001-radio-1.4-legacy-Answer-the-requests-that-a-1.0-back.patch
git -C hardware/lineage/interfaces apply ../../../device/samsung/chagalllte/patches/hardware_lineage_interfaces/0002-radio-1.4-legacy-Place-emergency-calls-through-the-1.patch
git -C hardware/lineage/interfaces apply ../../../device/samsung/chagalllte/patches/hardware_lineage_interfaces/0003-radio-1.4-legacy-Find-the-backend-under-its-own-inst.patch
git -C hardware/lineage/interfaces apply ../../../device/samsung/chagalllte/patches/hardware_lineage_interfaces/0004-radio-1.4-legacy-Serve-AIDL-IRadioConfig-for-a-singl.patch
git -C hardware/samsung_slsi/exynos apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_exynos/0001-libhwc-Use-String8-c_str-in-the-dump.patch
git -C hardware/samsung_slsi/exynos apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_exynos/0002-hack-ExynosMPPv2-forceIncStrong.patch
git -C hardware/samsung_slsi/exynos apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_exynos/0003-ExynosMPP-Release-the-free-thread-through-its-refere.patch
git -C hardware/samsung_slsi/exynos apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_exynos/0004-libfimg4x-Fix-a-Wunreachable-code-loop-increment-com.patch
git -C hardware/samsung_slsi/exynos apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_exynos/0005-ExynosOverlayDisplay-Let-bar-sized-windows-exceed-th.patch
git -C hardware/samsung_slsi/exynos apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_exynos/0006-exynos-Take-the-kernel-headers-from-generated_kernel.patch
git -C hardware/samsung_slsi/exynos apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_exynos/0007-exynos-Install-the-HAL-modules-and-their-libraries-t.patch
git -C hardware/samsung_slsi/exynos5420 apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_exynos5420/0001-exynos5420-Build-the-MobiCore-daemon-and-libraries-o.patch
git -C hardware/samsung_slsi/exynos5420 apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_exynos5420/0002-exynos5420-Take-the-kernel-headers-from-generated_ke.patch
git -C hardware/samsung_slsi/exynos5420 apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_exynos5420/0003-exynos5420-Install-libhwjpeg-to-vendor.patch
git -C hardware/samsung_slsi/openmax apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_openmax/0001-exynos_omx-Report-one-AVC-profile-entry-per-profile.patch
git -C hardware/samsung_slsi/openmax apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_openmax/0002-exynos_omx-Fix-the-decoder-output-port-in-metadata-m.patch
git -C hardware/samsung_slsi/openmax apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_openmax/0003-exynos_omx-Enable-dynamic-output-buffers-for-the-AVC.patch
git -C hardware/samsung_slsi/openmax apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_openmax/0004-openmax-Take-the-kernel-headers-from-generated_kerne.patch
git -C hardware/samsung_slsi/openmax apply ../../../device/samsung/chagalllte/patches/hardware_samsung_slsi_openmax/0005-openmax-Install-the-OMX-core-and-components-to-vendo.patch
git -C packages/apps/Launcher3 apply ../../../device/samsung/chagalllte/patches/packages_apps_Launcher3/0001-Taskbar-Do-not-restart-the-shade-animation-for-an-un.patch
git -C packages/apps/Launcher3 apply ../../../device/samsung/chagalllte/patches/packages_apps_Launcher3/0002-Taskbar-Skip-identical-navigation-button-tints.patch
git -C packages/apps/Launcher3 apply ../../../device/samsung/chagalllte/patches/packages_apps_Launcher3/0003-Taskbar-Sample-behind-the-stashed-handle-only-while-.patch
git -C packages/apps/Launcher3 apply ../../../device/samsung/chagalllte/patches/packages_apps_Launcher3/0004-Launcher3-Allow-a-simpler-return-home-animation.patch
git -C packages/apps/Launcher3 apply ../../../device/samsung/chagalllte/patches/packages_apps_Launcher3/0005-Taskbar-Skip-the-rotation-rebuild-of-a-taskbar-built.patch
git -C packages/apps/Settings apply ../../../device/samsung/chagalllte/patches/packages_apps_Settings/0001-Settings-Offer-2G-network-protection-on-a-legacy-rad.patch
git -C packages/apps/SetupWizard apply ../../../device/samsung/chagalllte/patches/packages_apps_SetupWizard/0001-SetupWizard-Offer-the-navigation-mode-when-a-navigat.patch
git -C packages/apps/Updater apply ../../../device/samsung/chagalllte/patches/packages_apps_Updater/0001-Updater-Let-devices-hide-the-recovery-update-option.patch
git -C packages/apps/WallpaperPicker2 apply ../../../device/samsung/chagalllte/patches/packages_apps_WallpaperPicker2/0001-WallpaperPicker2-Decode-thumbnail-resources-at-full-.patch
git -C packages/apps/WallpaperPicker2 apply ../../../device/samsung/chagalllte/patches/packages_apps_WallpaperPicker2/0002-WallpaperPicker2-Key-cached-resource-images-by-thumb.patch
git -C packages/modules/Connectivity apply ../../../device/samsung/chagalllte/patches/packages_modules_Connectivity/0001-Allow-failing-to-load-bpf-programs-for-BPF-less-devi.patch
git -C packages/modules/Connectivity apply ../../../device/samsung/chagalllte/patches/packages_modules_Connectivity/0002-Support-non-working-BPF-maps-on-old-BPF-less-kernel.patch
git -C packages/modules/Connectivity apply ../../../device/samsung/chagalllte/patches/packages_modules_Connectivity/0003-Additional-bpf-prevent-crash.patch
git -C packages/modules/Connectivity apply ../../../device/samsung/chagalllte/patches/packages_modules_Connectivity/0004-Some-additional-handling-of-bpf-less-device.patch
git -C packages/modules/Connectivity apply ../../../device/samsung/chagalllte/patches/packages_modules_Connectivity/0005-NetworkStatsService-Run-without-the-BPF-stats-maps.patch
git -C packages/modules/Connectivity apply ../../../device/samsung/chagalllte/patches/packages_modules_Connectivity/0006-ClatCoordinator-make-CLAT-permission-checks-non-fata.patch
git -C packages/modules/Connectivity apply ../../../device/samsung/chagalllte/patches/packages_modules_Connectivity/0007-libeventpolling-Skip-the-BPF-ring-buffers-that-are-n.patch
git -C packages/modules/Connectivity apply ../../../device/samsung/chagalllte/patches/packages_modules_Connectivity/0008-ClatCoordinator-Start-clatd-without-the-cookie-tag-m.patch
git -C packages/modules/Connectivity apply ../../../device/samsung/chagalllte/patches/packages_modules_Connectivity/0009-libnetworkstats-Read-interface-stats-from-xt_qtaguid.patch
git -C packages/modules/Connectivity apply ../../../device/samsung/chagalllte/patches/packages_modules_Connectivity/0010-libnetworkstats-Read-UID-stats-from-xt_qtaguid-witho.patch
git -C packages/modules/DnsResolver apply ../../../device/samsung/chagalllte/patches/packages_modules_DnsResolver/0001-Dont-abort-if-the-DnsHelper-failed-to-init-on-BPF-le.patch
git -C system/core apply ../../device/samsung/chagalllte/patches/system_core/0001-libprocessgroup-Apply-the-v1-controller-owner-and-mo.patch
git -C system/core apply ../../device/samsung/chagalllte/patches/system_core/0002-libprocessgroup-Wait-on-cgroup.procs-when-the-hierar.patch
git -C system/core apply ../../device/samsung/chagalllte/patches/system_core/0003-tombstoned-Restore-the-fallback-for-kernels-without-.patch
git -C system/libhwbinder apply ../../device/samsung/chagalllte/patches/system_libhwbinder/0001-Don-t-crash-Binder-threadpool-cannot-be-shrunk-after.patch
git -C system/memory/libmeminfo apply ../../../device/samsung/chagalllte/patches/system_memory_libmeminfo/0001-libmeminfo-Skip-the-GPU-memory-map-when-it-is-missin.patch
git -C system/memory/lmkd apply ../../../device/samsung/chagalllte/patches/system_memory_lmkd/0001-lmkd-Skip-monitor-initialization-with-the-in-kernel-.patch
git -C system/netd apply ../../device/samsung/chagalllte/patches/system_netd/0001-BandwidthController-Skip-the-xt_bpf-rules-on-kernels.patch
git -C system/netd apply ../../device/samsung/chagalllte/patches/system_netd/0002-BandwidthController-Add-owner-rules-for-the-xt_qtagu.patch
git -C system/vold apply ../../device/samsung/chagalllte/patches/system_vold/0001-Vfat-Do-not-set-time_offset-on-mount.patch
git -C vendor/samsung/chagall-common apply ../../../device/samsung/chagalllte/patches/vendor_samsung_chagall-common/0001-chagall-common-Drop-the-Validity-fingerprint-blobs.patch
git -C vendor/samsung/chagalllte apply ../../../device/samsung/chagalllte/patches/vendor_samsung_chagalllte/0001-chagalllte-Apply-the-blob-edits-of-extract-files.sh.patch
git -C vendor/samsung/chagalllte apply ../../../device/samsung/chagalllte/patches/vendor_samsung_chagalllte/0002-chagalllte-Stop-installing-the-legacy-IR-HAL.patch
git -C vendor/samsung/universal5420-common apply ../../../device/samsung/chagalllte/patches/vendor_samsung_universal5420-common/0001-universal5420-common-Drop-dead-links-from-the-Mali-a.patch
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
