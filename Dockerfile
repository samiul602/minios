# Build environment for MiniOS (used by build.bat on Windows).
# It contains the compiler, assembler and GRUB tools needed by "make".
FROM ubuntu:24.04
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        make gcc gcc-multilib nasm binutils grub-pc-bin grub-common xorriso mtools \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
CMD ["make"]
