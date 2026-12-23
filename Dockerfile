# syntax=docker/dockerfile:1
# Fairweather - native Qt 6 desktop weather app, container image.
# Author: Kristopher Craig
#
# Build:  docker build -t fairweather .
# Run:    see docs/DOCKER.md

# ---------- Build stage ----------
FROM ubuntu:24.04 AS build

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
        ninja-build \
        libbz2-dev libqt6opengl6-dev qt6-base-dev \
        ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY . .

RUN cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build \
    && QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure \
    && strip build/fairweather \
    && cmake --install build --prefix /out/usr

# ---------- Runtime stage ----------
FROM ubuntu:24.04

LABEL org.opencontainers.image.title="Fairweather" \
      org.opencontainers.image.description="Native cross-platform desktop weather application built with C++17 and Qt 6" \
      org.opencontainers.image.authors="Kristopher Craig" \
      org.opencontainers.image.source="https://github.com/lord3nd3r/fairweather" \
      org.opencontainers.image.licenses="MIT"

ENV DEBIAN_FRONTEND=noninteractive

# Apply latest Ubuntu security updates, then install Qt 6 runtime, X11/Wayland plugins, OpenGL/EGL, fonts, and TLS certificates.
RUN apt-get update && apt-get upgrade -y --no-install-recommends && apt-get install -y --no-install-recommends \
        libbz2-1.0 'libqt6concurrent6*' libqt6core6t64 \
        libqt6gui6t64 \
        libqt6widgets6t64 \
        libqt6network6t64 \
        libqt6dbus6t64 \
        'libqt6openglwidgets6*' libqt6opengl6t64 \
        qt6-qpa-plugins \
        qt6-wayland \
        libgl1 \
        libegl1 \
        libfontconfig1 \
        libxkbcommon0 \
        libxkbcommon-x11-0 \
        libxcb-cursor0 \
        fonts-dejavu-core \
        ca-certificates \
    && rm -rf /var/lib/apt/lists/*

COPY --from=build /out/usr/ /usr/
COPY LICENSE /usr/share/doc/fairweather/LICENSE

# Run as an unprivileged user. Home holds settings (~/.config/Fairweather) and caches.
RUN (userdel -r ubuntu 2>/dev/null || true) \
    && useradd --create-home --uid 1000 --shell /bin/bash fairweather \
    && mkdir -p /home/fairweather/.config /home/fairweather/.cache \
    && chown -R fairweather:fairweather /home/fairweather

ENV HOME=/home/fairweather \
    XDG_CONFIG_HOME=/home/fairweather/.config \
    XDG_CACHE_HOME=/home/fairweather/.cache \
    QT_X11_NO_MITSHM=1

USER fairweather
WORKDIR /home/fairweather

ENTRYPOINT ["/usr/bin/fairweather"]
