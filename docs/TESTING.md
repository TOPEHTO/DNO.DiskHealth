# Test plan

Automated:
- ATA healthy/sector warnings, unknown SSD raw fields, historical errors.
- NVMe failure bits, consumed endurance >100, media errors.
- Missing and malformed data, unknown format version, standby/partial responses.
- Exact integers beyond 2^53 and 64-bit string companions.
- Export allowlist excluding serial/WWN/vendor data.
- SQLite persistence and separation of device histories.
- Qt offscreen startup, demo data display and screenshot.

Manual target-hardware checklist (not implied by automated tests):
1. Install the rosa2021.1 RPM on MOS Desktop 12 x86_64 with a working polkit agent.
2. Authorize as an active local user. Cancel authorization once and verify
   that the GUI stays responsive and explains the failure.
3. Compare SATA and NVMe values with smartctl output on the same devices.
4. Unplug a USB drive during refresh; verify failure/unknown state.
5. Reconnect a replacement drive using the same /dev path and verify rescan.
6. Test no-wake behavior on an actual HDD and USB bridge.
7. Verify X11/Wayland, tray notifications, HiDPI and login autostart.
8. Suspend/resume; verify polling resumes and old timestamps remain visible.
9. Verify two disks are polled without overlapping requests.
10. Verify report identifiers are hidden.
11. Verify D-Bus calls from inactive/remote sessions are rejected.
12. Remove/update the RPM; verify the D-Bus service is stopped/reloaded
    and user data is preserved.


0.2.0 additions:
- Automated: USB without SMART vs unknown bridge, SCSI counters, localized
  diagnostics, command/value allowlist, startup read without clicking Scan,
  switching to USB then SAS with no stale ATA rows.
- Manual: supported/unsupported short and long self-tests, abort and progress;
  each modification must show target confirmation and separate polkit auth.
- Manual: RAID physical targets and slot replacement between read/operation.
- Manual: supported ATA APM/AAM/standby values and SMART enable/disable; record
  original settings first and restore them. Never use critical production
  hardware merely to validate an untested command path.

0.2.1 UI regressions explicitly load source fixtures through DNO_DISKHEALTH_DEMO_DIR
(demo-only override) so an older installed package cannot mask fixture changes.

0.3.0:
- Exact NVMe data-unit conversion (512000 bytes), including counters larger than
  uint64; bytes vs command counts, decimal GB/TB and hidden unknown vendor fields.
- USB basic-info fallback, explicit unavailable SMART, preservation of real
  failure flags; per-row, report, tab, button and combo-item tooltips.
- Read-only QEMU USB mass storage is exercised through the installed system
  D-Bus service: discover, read despite unsupported bridge, disconnect, reject
  stale token, reconnect, read with new token. This does not replace a test on
  the user's physical USB flash drive or a graphical polkit session.
