Name:           dno-diskhealth
Version:        0.4.0
Release:        1%{?dist}
Summary:        Native SMART health monitor for HDD and SSD
# ROSA rpmlint uses legacy license names; SPDX equivalent: GPL-3.0-or-later.
License:        GPLv3+
Group:          System/Kernel and hardware
Packager:       DNO.DiskHealth contributors
Vendor:         DNO.DiskHealth contributors
ExclusiveArch:  x86_64
Source0:        %{name}-%{version}.tar.gz
BuildRequires:  gcc-c++
BuildRequires:  cmake
BuildRequires:  make
BuildRequires:  pkgconfig(Qt5Widgets)
BuildRequires:  pkgconfig(Qt5DBus)
BuildRequires:  pkgconfig(Qt5Sql)
BuildRequires:  pkgconfig(Qt5Test)
BuildRequires:  lib64qt5gui5-offscreen
BuildRequires:  lib64qt5sql5-sqlite
Requires:       qt5-qtcore-i18n
Requires:       smartmontools
Requires:       polkit
Requires:       dbus
Requires:       qt5-output-driver-x11
Requires:       qt5-database-plugin-sqlite

%description
DNO.DiskHealth reads SMART health information via smartmontools.
Includes ATA and NVMe diagnostics, local temperature history,
privacy-preserving exports and an offline demo. The graphical interface
runs without root; a restricted system D-Bus service uses polkit.

%prep
%setup -q

%build
sh packaging/check-target.sh rosa2021.1 2.33
cmake -S . -B build \
    -DDNO_QT_MAJOR_VERSION=5 \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo \
    -DCMAKE_INSTALL_PREFIX=%{_prefix} \
    -DCMAKE_INSTALL_LIBDIR=%{_lib} \
    -DCMAKE_INSTALL_LIBEXECDIR=%{_libexecdir} \
    -DBUILD_TESTING=ON
cmake --build build --parallel 2

%check
ctest --test-dir build --output-on-failure
QT_QPA_PLATFORM=offscreen build/dno-diskhealth --smoke-test --lang ru

%install
DESTDIR=%{buildroot} cmake --install build

%post
if [ -d /run/systemd/system ]; then
    /usr/bin/systemctl daemon-reload >/dev/null 2>&1 || :
fi

%preun
if [ "$1" -eq 0 ] && [ -d /run/systemd/system ]; then
    /usr/bin/systemctl stop dno-diskhealth.service >/dev/null 2>&1 || :
fi

%postun
if [ -d /run/systemd/system ]; then
    /usr/bin/systemctl daemon-reload >/dev/null 2>&1 || :
    if [ "$1" -ge 1 ]; then
        /usr/bin/systemctl try-restart dno-diskhealth.service >/dev/null 2>&1 || :
    fi
fi

%files
%license LICENSE
%doc README.md SECURITY.md CONTRIBUTING.md THIRD_PARTY_NOTICES.md docs/
%{_bindir}/dno-diskhealth
%{_libexecdir}/dno-diskhealth-service
%{_prefix}/lib/systemd/system/dno-diskhealth.service
%{_datadir}/dbus-1/system-services/org.dno.DiskHealth.service
%{_datadir}/dbus-1/system.d/org.dno.DiskHealth.conf
%{_datadir}/polkit-1/actions/org.dno.DiskHealth.policy
%{_datadir}/applications/org.dno.DiskHealth.desktop
%{_datadir}/metainfo/org.dno.DiskHealth.metainfo.xml
%{_datadir}/icons/hicolor/scalable/apps/org.dno.DiskHealth.svg
%{_datadir}/dno-diskhealth/
%{_mandir}/man1/dno-diskhealth.1*

%changelog
* Wed Nov 25 2026 DNO.DiskHealth contributors - 0.4.0-1
- Read-only direct-I/O speed test and USB connection assessment.
* Tue Nov 24 2026 DNO.DiskHealth contributors - 0.3.0-1
- Readable metrics and units, contextual help, USB basic-information fallback.
* Tue Nov 24 2026 DNO.DiskHealth contributors - 0.2.1-1
- Human-readable capacity, separate current and previous self-test status.
- Interactive drive selection, precise polkit errors and operation snapshots.
* Fri Nov 20 2026 DNO.DiskHealth contributors - 0.2.0-1
- Automatic startup scan, Russian UI, USB capability reporting.
- SCSI diagnostics, discovered RAID targets and authorized drive operations.
* Fri Nov 20 2026 DNO.DiskHealth contributors - 0.1.1-1
- Build for MOS Desktop 12 / rosa2021.1 with glibc 2.33 and Qt 5.
- Reject mismatched build environments before compilation.
* Thu Nov 19 2026 DNO.DiskHealth contributors - 0.1.0-1
- Initial ROSA package.

