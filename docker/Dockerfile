FROM debian:bookworm-slim AS base

###################################################################################
### Build rbgds which is used to build assembly code for the Gameboy
###################################################################################
FROM base AS build-rgbds

RUN apt-get update && DEBIAN_FRONTEND=noninteractive \
    apt-get install -y --no-install-recommends \
        sudo make cmake gcc build-essential \
        libpng-dev bison git ca-certificates pkg-config

RUN git clone https://github.com/gbdev/rgbds.git rgbds && \
    cd rgbds && \
    git checkout v0.7.0

WORKDIR rgbds

RUN make -j$(nproc) CXXFLAGS="-O3 -flto -DNDEBUG -static" PKG_CONFIG="pkg-config --static" Q=

RUN mkdir -p /opt/rgbds/bin && \
    cp rgbasm rgblink rgbfix rgbgfx /opt/rgbds/bin

###################################################################################
### Install bin2c
###################################################################################
FROM base AS build-bin2c

RUN apt-get update && DEBIAN_FRONTEND=noninteractive \
    apt-get install -y --no-install-recommends \
        sudo make gcc build-essential

COPY ./bin2c bin2c
WORKDIR bin2c
RUN make -j$(nproc)
RUN mkdir -p /opt/bin2c/bin && \
    cp bin2c /opt/bin2c/bin

###################################################################################
### Install gbaheader
###################################################################################
FROM base AS build-gbaheader

RUN apt-get update && DEBIAN_FRONTEND=noninteractive \
    apt-get install -y --no-install-recommends \
        make gcc libc6-dev

COPY ./gbaheader gbaheader
WORKDIR gbaheader
RUN make -j$(nproc)
RUN mkdir -p /opt/gbaheader/bin && \
    cp gbaheader /opt/gbaheader/bin

###################################################################################
### Rust base
###################################################################################
FROM base AS rust-base

RUN apt-get update && DEBIAN_FRONTEND=noninteractive \
    apt-get install -y --no-install-recommends \
        build-essential \
        ca-certificates \
        curl \
        pkg-config

RUN curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh -s -- -y

###################################################################################
### Install png2bin
###################################################################################
FROM rust-base AS build-png2bin

COPY ./png2bin png2bin
WORKDIR png2bin
RUN . "$HOME/.cargo/env" && cargo build --release
RUN mkdir -p /opt/png2bin/bin && \
    cp target/release/png2bin /opt/png2bin/bin

###################################################################################
### Install sdcc
###################################################################################
FROM base AS build-sdcc

RUN apt-get update && DEBIAN_FRONTEND=noninteractive \
    apt-get install -y --no-install-recommends \
        bison flex g++ make patch wget xz-utils zlib1g-dev libboost-all-dev \
        bzip2 ca-certificates && \
    rm -rf /var/lib/apt/lists/*

RUN wget https://sourceforge.net/projects/sdcc/files/sdcc/4.4.0/sdcc-src-4.4.0.tar.bz2
RUN tar xf sdcc-src-4.4.0.tar.bz2
RUN mkdir -p /opt/sdcc
RUN cd sdcc-4.4.0 && \
    ./configure \
        --prefix=/opt/sdcc \
        --disable-pic14-port \
        --disable-pic16-port && \
    make -j$(nproc)
RUN cd sdcc-4.4.0 && \
    make install

###################################################################################
### Install Arm GNU Toolchain (arm-none-eabi) used to build the GBA code
###################################################################################
# Same GCC version (13.2) as devkitARM r63, which earlier GBA builds used.
FROM base AS arm-toolchain

ARG ARM_TOOLCHAIN_VERSION=13.2.rel1

RUN apt-get update && DEBIAN_FRONTEND=noninteractive \
    apt-get install -y --no-install-recommends \
        ca-certificates curl xz-utils && \
    rm -rf /var/lib/apt/lists/*

RUN name=arm-gnu-toolchain-${ARM_TOOLCHAIN_VERSION}-$(uname -m)-arm-none-eabi && \
    url=https://developer.arm.com/-/media/Files/downloads/gnu/${ARM_TOOLCHAIN_VERSION}/binrel && \
    curl -fsSL -o ${name}.tar.xz ${url}/${name}.tar.xz && \
    curl -fsSL -o ${name}.tar.xz.sha256asc ${url}/${name}.tar.xz.sha256asc && \
    sha256sum -c ${name}.tar.xz.sha256asc && \
    mkdir -p /opt/arm-none-eabi && \
    tar xf ${name}.tar.xz -C /opt/arm-none-eabi --strip-components=1 && \
    rm ${name}.tar.xz && \
    rm -rf /opt/arm-none-eabi/share/doc

###################################################################################
### Final build image
###################################################################################
FROM base

RUN apt-get update \
  && apt-get install -y make \
  && rm -rf /var/lib/apt/lists/*

COPY --from=build-sdcc      /opt  /opt
COPY --from=build-rgbds     /opt  /opt
COPY --from=build-bin2c     /opt  /opt
COPY --from=build-gbaheader /opt  /opt
COPY --from=build-png2bin   /opt  /opt
COPY --from=arm-toolchain   /opt  /opt

ENV PATH /opt/sdcc/bin:$PATH
ENV PATH /opt/rgbds/bin:$PATH
ENV PATH /opt/bin2c/bin:$PATH
ENV PATH /opt/gbaheader/bin:$PATH
ENV PATH /opt/png2bin/bin:$PATH
ENV PATH /opt/arm-none-eabi/bin:$PATH

# Tells the Makefile it runs inside the build container
ENV GB_SAVE_MANAGER_BUILD_ENV 1

WORKDIR /workdir

CMD bash
