#!/bin/sh
set -eu
cmake -S . -B build -DDNO_QT_MAJOR_VERSION="${DNO_QT_MAJOR_VERSION:-5}" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build --parallel "${JOBS:-2}"
ctest --test-dir build --output-on-failure
QT_QPA_PLATFORM=offscreen build/dno-diskhealth --smoke-test --lang ru

