#!/bin/sh
# Fail before compiling if the RPM is being built for the wrong ROSA ABI.
set -eu
expected_platform=${1:?Expected ROSA platform is required}
expected_glibc=${2:?Expected glibc version is required}
actual_platform=$(sed -n 's/^ROSA_OS_PLATFORM=//p' /etc/os-release | tr -d '"')
actual_glibc=$(rpm -q --qf '%{VERSION}\n' glibc.x86_64 | sort -u)
if [ "$actual_platform" != "$expected_platform" ] || [ "$actual_glibc" != "$expected_glibc" ]; then
    printf 'Wrong build target: platform=%s glibc=%s; expected %s / %s\n' "$actual_platform" "$actual_glibc" "$expected_platform" "$expected_glibc" >&2
    exit 1
fi
printf 'Verified build target: %s / glibc %s\n' "$actual_platform" "$actual_glibc"
