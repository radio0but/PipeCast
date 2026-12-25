#!/usr/bin/env bash
set -euo pipefail
export DEBIAN_FRONTEND=noninteractive
distro=${1:?distribution}
case "$distro" in
  ubuntu-24.04|ubuntu-22.04|debian-13)
    apt-get update
    apt-get install -y --no-install-recommends build-essential cmake pkg-config qtbase5-dev libpipewire-0.3-dev libshout3-dev libogg-dev libvorbis-dev dpkg-dev file ca-certificates pipewire
    format=DEB ;;
  fedora)
    dnf install -y gcc-c++ cmake make pkgconf-pkg-config qt5-qtbase-devel pipewire-devel libshout-devel libogg-devel libvorbis-devel rpm-build pipewire
    format=RPM ;;
  opensuse-tumbleweed)
    zypper --non-interactive refresh
    zypper --non-interactive install gcc-c++ cmake make pkg-config libqt5-qtbase-devel pipewire-devel libshout-devel libogg-devel libvorbis-devel rpm-build pipewire
    format=RPM ;;
  arch)
    pacman -Syu --noconfirm --needed base-devel cmake git pkgconf qt5-base pipewire libpipewire libshout libogg libvorbis
    format=ARCH ;;
  *) echo "Unsupported build distribution: $distro" >&2; exit 1 ;;
esac
cmake -S /src -B /tmp/pipecast-build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/pipecast-build --parallel 2
bin=/tmp/pipecast-build/pipecast
test -x "$bin"
ldd "$bin" | tee /tmp/pipecast-ldd
! grep -q 'not found' /tmp/pipecast-ldd
# The genuine Qt window must remain alive until timeout when run offscreen.
rc=0
QT_QPA_PLATFORM=offscreen timeout 3s "$bin" >/tmp/pipecast-smoke.log 2>&1 || rc=$?
cat /tmp/pipecast-smoke.log
test "$rc" -eq 124
mkdir -p /out /tmp/pipecast-archive
install -m755 "$bin" /tmp/pipecast-archive/pipecast
install -m644 /src/README.md /tmp/pipecast-archive/README.md
tar -C /tmp/pipecast-archive -czf "/out/pipecast-0.1.0-$distro-x86_64.tar.gz" pipecast README.md
case "$format" in
  DEB)
    (cd /tmp/pipecast-build && cpack -G DEB -B /tmp/pipecast-pack)
    package=$(find /tmp/pipecast-pack -maxdepth 1 -name '*.deb' -print -quit)
    test -n "$package"
    dpkg-deb --info "$package"
    dpkg -i "$package"
    install -m644 "$package" "/out/pipecast-0.1.0-$distro-amd64.deb"
    ;;
  RPM)
    (cd /tmp/pipecast-build && cpack -G RPM -B /tmp/pipecast-pack)
    package=$(find /tmp/pipecast-pack -maxdepth 1 -name '*.rpm' -print -quit)
    test -n "$package"
    rpm -qpR "$package"
    # Only the RPM just built in this isolated container is unsigned.
    rpm --nosignature -i "$package"
    install -m644 "$package" "/out/pipecast-0.1.0-$distro-x86_64.rpm"
    ;;
  ARCH)
    useradd -m pipecastbuilder
    mkdir /tmp/pipecast-pkg
    cp /src/packaging/PKGBUILD /src/packaging/pipecast.desktop "$bin" /tmp/pipecast-pkg/
    chown -R pipecastbuilder:pipecastbuilder /tmp/pipecast-pkg
    (cd /tmp/pipecast-pkg && runuser -u pipecastbuilder -- makepkg --noconfirm --nodeps)
    package=$(find /tmp/pipecast-pkg -maxdepth 1 -name '*.pkg.tar.zst' -print -quit)
    test -n "$package"
    pacman -U --noconfirm "$package"
    install -m644 "$package" /out/
    ;;
esac
rc=0
QT_QPA_PLATFORM=offscreen timeout 3s /usr/bin/pipecast >/tmp/pipecast-installed-smoke.log 2>&1 || rc=$?
cat /tmp/pipecast-installed-smoke.log
test "$rc" -eq 124
