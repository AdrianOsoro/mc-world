#!/usr/bin/env bash
# For GitHub's machines, in the image gcc:16.2.0: installs CMake, Ninja and zlib, from Debian's archive as it was on one day, and ccache, so that every run gets the
# same versions. THIRD_PARTY.md names them. Not for your own computer.
set -euo pipefail
[[ ${CI:-} == true ]] || { echo "only for GitHub's machines: it replaces the list of where packages come from" >&2; exit 2; }
rm -f /etc/apt/sources.list /etc/apt/sources.list.d/*
archive=https://snapshot.debian.org/archive day=20261230T000000Z signed=signed-by=/usr/share/keyrings/debian-archive-keyring.gpg
cat > /etc/apt/sources.list.d/pinned.list <<END
deb [check-valid-until=no $signed] $archive/debian/$day trixie main
deb [check-valid-until=no $signed] $archive/debian/$day trixie-updates main
deb [check-valid-until=no $signed] $archive/debian-security/$day trixie-security main
END
apt-get -o Acquire::Retries=5 update -qq
apt-get -o Acquire::Retries=5 install -y -qq --no-install-recommends cmake=3.31.6-2 ninja-build=1.12.1-1 'zlib1g-dev=1:1.3.dfsg+really1.3.1-1+deb13u1'
# Not Debian's, which is older: that one takes -march=native for the same on every machine, and GitHub's machines differ.
archive=ccache-4.13.6-linux-x86_64-musl-static
curl -sSfL --retry 5 "https://github.com/ccache/ccache/releases/download/v4.13.6/$archive.tar.gz" -o /tmp/ccache.tar.gz
echo "09e0547a0c3b250a76675c33130366f1399f3580842fb360c052520d56214ead  /tmp/ccache.tar.gz" | sha256sum -c
tar -xzf /tmp/ccache.tar.gz -C /tmp
install "/tmp/$archive/ccache" /usr/local/bin/ccache
