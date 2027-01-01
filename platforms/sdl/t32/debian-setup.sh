# Sourced in a debian:bullseye container by build-debian.sh and the workflows: Debian 11's GCC 10 armhf compiler.
export DEBIAN_FRONTEND=noninteractive
# Debian 11 has left the main mirrors. snapshot.debian.org keeps every dated state of the archive, and the image
# names the one it was made from in commented lines; fall back to a fixed date.
L=/etc/apt/sources.list
if grep -q '^# *deb http://snapshot' "$L"; then
    sed -n 's/^# *\(deb http:\/\/snapshot\)/\1/p' "$L" > "$L.new" && mv "$L.new" "$L"
else
    S=http://snapshot.debian.org/archive; D=20260815T000000Z
    printf 'deb %s/debian/%s bullseye main\ndeb %s/debian-security/%s bullseye-security main\n' $S $D $S $D > "$L"
fi
cat "$L"
printf 'Acquire::Check-Valid-Until "false";\nAcquire::Retries "8";\n' > /etc/apt/apt.conf.d/99snapshot
apt-get update -qq
apt-get install -y -qq --no-install-recommends ca-certificates curl bzip2 xz-utils binutils file git make perl \
    python3-pip gcc libc6-dev gcc-arm-linux-gnueabihf g++-arm-linux-gnueabihf libc6-dev-armhf-cross >/dev/null
pip3 install -q "cmake>=3.24,<4"   # CMakeLists.txt uses LINK_GROUP; Debian 11 has 3.18
export T32_PREFIX=arm-linux-gnueabihf- T32_GLIBC=sysroot
