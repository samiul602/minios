#!/bin/sh
# build.sh - same as build.bat, for Linux/macOS/WSL users with Docker.
set -e
cd "$(dirname "$0")"
docker build -t minios-build .
docker run --rm -v "$PWD":/src minios-build make
echo "Build OK: build/minios.iso  (run: qemu-system-i386 -cdrom build/minios.iso -m 64M)"
