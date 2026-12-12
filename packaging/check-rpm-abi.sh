#!/bin/sh
# Validate the generated package, rather than trusting spec/source settings.
set -eu
package=${1:?Usage: check-rpm-abi.sh package.rpm}
test "$(rpm -qp --qf '%{ARCH}' "$package")" = x86_64
test "$(rpm -qp --qf '%{DISTTAG}' "$package")" = rosa2021.1
requirements=$(rpm -qp --requires "$package")
if printf '%s\n' "$requirements" | grep -Eq 'Qt6|qt6-|GLIBC_PRIVATE'; then
    printf '%s\n' 'Unexpected Qt6/private glibc dependency' >&2
    exit 1
fi
too_new=$(printf '%s\n' "$requirements" | sed -n 's/.*GLIBC_\([0-9.]*\).*/\1/p' | awk -F. '$1>2 || ($1==2 && $2>33)')
if [ -n "$too_new" ]; then
    printf 'glibc requirements exceed MOS 12: %s\n' "$too_new" >&2
    exit 1
fi
printf '%s\n' "$requirements"
printf '%s\n' 'ABI_OK: rosa2021.1 / x86_64 / glibc <= 2.33 / no Qt6'
