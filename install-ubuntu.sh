#!/usr/bin/env bash
set -eu
sudo apt update
sudo apt install -y build-essential pkg-config qt6-base-dev libgl-dev qmake6 git bc perl python3
if ! command -v qemu-system-riscv64 >/dev/null; then
  if apt-cache show qemu-system-riscv 2>/dev/null | grep '^Package: qemu-system-riscv$' >/dev/null; then
    sudo apt install -y qemu-system-riscv
  else
    sudo apt install -y qemu-system-misc
  fi
fi
sudo apt install -y gcc-riscv64-unknown-elf binutils-riscv64-unknown-elf
qemu-system-riscv64 --version
riscv64-unknown-elf-gcc --version
