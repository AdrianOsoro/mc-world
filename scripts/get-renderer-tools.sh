#!/usr/bin/env bash
# For GitHub's machines, in the image fedora:45: installs what it takes to build the renderer as well. The shader compiler in scripts/engine-packages.txt
# is Fedora's own and needs Fedora's C library, which is newer than that of the image gcc:16.2.0. All comes from the repository "fedora", which stays as it
# was on the day of the release, and never from "updates": so every run gets the same versions. THIRD_PARTY.md names them. Not for your own computer.
set -euo pipefail
[[ ${CI:-} == true ]] || { echo "only for GitHub's machines: it takes the place of installed packages" >&2; exit 2; }
dnf install -y -q --repo fedora --allowerasing gcc-c++ cmake ninja-build ccache zlib-ng-compat-devel cpio spirv-tools-libs libasan libubsan
rpm -q gcc-c++ cmake ninja-build ccache glibc
cd "$(dirname "$0")/.."
scripts/get-engine-packages.sh
