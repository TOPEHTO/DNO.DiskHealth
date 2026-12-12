# Architecture and reference analysis

Compatibility correction in 0.1.1: the user's actual system is MOS Desktop 12,
ROSA platform rosa2021.1, glibc 2.33. The initial rosa13/Qt6 binary is incompatible.
The replacement is built in a separate rosa2021.1 rootfs with Qt 5.15. Runtime
platform/SQLite plugin dependencies use ROSA virtual provides; the spec checks
the build platform and libc before compiling. Qt 6 remains an explicit source
build option. All release checks must be rerun for the new package.

Chosen design: independent Qt Widgets application, smartctl JSON adapter,
separate system D-Bus reader and polkit authorization. No Windows access layer
or third-party project source is reused. QDiskInfo was considered; a small
independent backend and strict fixed-operation authorization boundary were
preferred for this first implementation.

References inspected on 2026-11-19:

- CrystalDiskInfo HEAD: cabe686f0b09a8d0a777a24b410c0041630010ad
  https://github.com/hiyohiyo/CrystalDiskInfo
- QDiskInfo HEAD: c4b0ba8da96c90caaa4e8471fcc5ab49416f221c
  https://github.com/edisionnano/QDiskInfo
- smartmontools HEAD: 1440bbd39a45a70f77f462fa6c6b05d826b82175
  https://github.com/smartmontools/smartmontools
- ROSA repository: https://mirror.rosa.ru/rosa/rosa13/repository/x86_64/main/release/
- polkit CheckAuthorization/pkcheck and Qt QDBusContext official documentation.

| Reference function | Linux implementation | Verification / limitation |
|---|---|---|
| Disk selection | sysfs physical device discovery | Real hardware requires host testing |
| ATA SMART table | smartctl --json=v -a | Synthetic fixtures |
| NVMe health | native NVMe JSON fields | Critical warning bits and large counters tested |
| Health status | independent HealthEvaluator logic | No universal HDD percentage |
| Temperature graph | Qt painter + SQLite | Local persistence tests |
| Reports | allowlisted normalized JSON | Serial/WWN/vendor fields excluded |
| Alerts | desktop tray notifications | Desktop support required |
| USB | smartctl autodetection | Bridge-dependent |
| RAID passthrough | smartctl-discovered allowlisted targets | Controller/driver dependent; hardware testing pending |
| AAM/APM, SMART, standby, self-tests | fixed Operate API + separate polkit action | Value allowlist tested; hardware testing pending |

GUI -> asynchronous system D-Bus -> authorization -> revalidated sysfs token ->
bounded smartctl child -> JSON -> model/evaluator -> UI/history.

Service never reads GUI-supplied paths and does not parse a shell command.
Qt DBus calls stay asynchronous in the GUI. The service serializes requests.
Two separate polkit actions govern reads and explicitly requested drive operations.


Version 0.2.0 adds automatic startup discovery, localized diagnostics and human-readable
reports, explicit USB capability states, SCSI counters, controller-discovered RAID
targets and a fixed drive operation API. Demo fixtures never access hardware.
