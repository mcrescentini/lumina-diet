# Build environment for the Linux packages (see packaging/linux/build-docker.sh).
# Ubuntu 22.04 keeps the glibc requirement low (2.35) and has WebKitGTK 4.1.
FROM ubuntu:22.04
ARG GO_VER=1.27.4
ARG NODE_VER=24.21.0
ARG WAILS_VER=v2.17.1
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
      build-essential ca-certificates curl xz-utils file pkg-config git python3-pip \
      nasm patchelf zlib1g-dev libgtk-3-dev libwebkit2gtk-4.1-dev libva-dev \
      dpkg-dev rpm \
 && rm -rf /var/lib/apt/lists/*
RUN pip3 install --no-cache-dir cmake==3.31.6 ninja==1.11.1.1 meson==1.7.0
RUN set -e; case "$(uname -m)" in x86_64) GA=amd64; NA=x64 ;; aarch64) GA=arm64; NA=arm64 ;; esac; \
    curl -fsSL "https://go.dev/dl/go${GO_VER}.linux-${GA}.tar.gz" | tar -C /usr/local -xz; \
    curl -fsSL "https://nodejs.org/dist/v${NODE_VER}/node-v${NODE_VER}-linux-${NA}.tar.xz" | tar -C /usr/local --strip-components 1 -xJ
ENV PATH=/usr/local/go/bin:/root/go/bin:$PATH
RUN go install github.com/wailsapp/wails/v2/cmd/wails@${WAILS_VER}
WORKDIR /work
