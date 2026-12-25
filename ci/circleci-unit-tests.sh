#!/usr/bin/env bash
#
# Build and run the unit tests in a Debian container. Nothing is uploaded.
#
# Copyright (c) 2026 Rick Gleason
#
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 3 of the License, or
# (at your option) any later version.

set -xe

export DEBIAN_FRONTEND=noninteractive
apt-get -q update
apt-get -q -y install build-essential cmake devscripts equivs gettext \
    libgtest-dev xauth xvfb
mk-build-deps -i -r -t "apt-get -q -y --no-install-recommends" \
    build-deps/control
rm -f *.changes *.buildinfo

git config --global --add safe.directory "$PWD"
git submodule update --init opencpn-libs

# BUILD_TYPE is required, the tests are not configured without it.
rm -rf build-tests
cmake -S . -B build-tests \
    -DCMAKE_BUILD_TYPE=Debug \
    -DBUILD_TYPE=tarball \
    -DBUILD_TESTING=ON
cmake --build build-tests --target vdr_tests --parallel "${NPROC:-2}"

# Fail also if no tests are found. Some tests need a display.
cd build-tests
mkdir -p test-results
xvfb-run -a ctest --output-on-failure --no-tests=error --timeout 300 \
    --output-junit test-results/ctest.xml
