# Linux build image: Ubuntu 24.04 with the README's packages, clang and Node.js. tools/docker-image.sh builds and
# tags it for tools/docker-build.sh and tools/linux-docker-check.sh. There is no build context: the scripts mount
# or copy the repository at run time.
FROM ubuntu:24.04@sha256:fe81560990fae86dc4743202b2cb4d3df98d0bcf949173cecef15ce1127ef852

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
      build-essential pkg-config cmake ninja-build git python3 \
      libasound2-dev libfreetype-dev libfontconfig1-dev \
      libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libxi-dev \
      libgtk-3-dev libwebkit2gtk-4.1-dev xvfb xauth \
      clang curl unzip ca-certificates xz-utils \
    && rm -rf /var/lib/apt/lists/*

# Node.js from nodejs.org (Ubuntu's own package is too old), checked against its SHASUMS256.txt.
RUN version=22.23.4 \
    && case "$(dpkg --print-architecture)" in \
         amd64) arch=x64 sha256=1805bcd35e6815559bd2eb97db438d3fdb0eb3a5e6a977b7c1badca76337e9ce ;; \
         arm64) arch=arm64 sha256=6287aa46b6c375d816e63ae66d024fbbfd70404825aabdfdf898a970871d2f4b ;; \
         *) echo "no pinned Node.js for $(dpkg --print-architecture)" >&2; exit 1 ;; \
       esac \
    && curl -fsSL -o /tmp/node.tar.xz "https://nodejs.org/dist/v$version/node-v$version-linux-$arch.tar.xz" \
    && echo "$sha256  /tmp/node.tar.xz" | sha256sum -c - \
    && tar -xJf /tmp/node.tar.xz -C /usr/local --strip-components=1 \
    && rm /tmp/node.tar.xz

RUN mkdir -p /src
WORKDIR /src
