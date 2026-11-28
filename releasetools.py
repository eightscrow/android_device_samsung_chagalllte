# SPDX-FileCopyrightText: 2026 eightscrow
# SPDX-License-Identifier: Apache-2.0

"""Device-specific additions to the chagalllte OTA package."""

# The chagalllte TWRP lists /system in the old fstab format (mount point
# first). GApps installers that read the block device from the first
# field then find no /system, so add an entry in the newer format to the
# recovery's in-memory fstab, once, when the old format is present.
_FSTAB = "/etc/recovery.fstab"
_SYSTEM_ENTRY = "/dev/block/bootdevice/by-name/SYSTEM /system ext4 defaults defaults"
_ADD_SYSTEM_ENTRY = (
    "[ -f {fstab} ] || exit 0; "
    "grep -q '^/system[[:space:]]' {fstab} || exit 0; "
    "grep -q '^{entry}$' {fstab} || echo '{entry}' >> {fstab}"
).format(fstab=_FSTAB, entry=_SYSTEM_ENTRY)


def FullOTA_InstallEnd(info):
  info.script.AppendExtra(
      'run_program("/sbin/sh", "-c", "{}");'.format(_ADD_SYSTEM_ENTRY))
