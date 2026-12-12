#!/bin/sh
# Read-only information needed to choose the correct ROSA build environment.
set -eu
printf '%s\n' '--- OS ---'
cat /etc/os-release
printf '\n--- Architecture ---\n'
uname -m
printf '\n--- glibc ---\n'
rpm -q glibc
printf '\n--- Installed Qt packages ---\n'
rpm -qa | grep -Ei 'qt5.*(core|widgets)|qt6.*(core|widgets)|lib64Qt[56](Core|Widgets)' || true
