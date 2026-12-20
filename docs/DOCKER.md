# Running Fairweather with Docker

[Back to Building from Source](BUILDING.md) · [Back to the Fairweather README](../README.md)

Fairweather is a desktop GUI application, so the container needs access to your
desktop's display server (X11 or Wayland). The image is built on Ubuntu 24.04 and
includes the Qt 6 runtime plus the X11 (`xcb`) and Wayland platform plugins. It is
built for `linux/amd64`.

## Get the image

Pull the published image from GitHub Container Registry:

```bash
docker pull ghcr.io/lord3nd3r/fairweather:latest
```

Version tags are also published, for example `ghcr.io/lord3nd3r/fairweather:0.2.2`.

Or load the image archive attached to the [GitHub Release](https://github.com/lord3nd3r/fairweather/releases):

```bash
docker load < fairweather-0.2.2-docker-amd64.tar.gz
# loads the image as fairweather:0.2.2
```

Or build it yourself from a checkout of the repository:

```bash
docker build -t fairweather:local .
```

The examples below use `ghcr.io/lord3nd3r/fairweather:latest`; substitute
`fairweather:0.2.2` or `fairweather:local` as appropriate. Podman works with the
same commands (`podman pull`, `podman run`, ...).

## Run on X11

```bash
docker run --rm \
  -e DISPLAY \
  -v /tmp/.X11-unix:/tmp/.X11-unix:ro \
  -v "$HOME/.Xauthority:/tmp/.Xauthority:ro" -e XAUTHORITY=/tmp/.Xauthority \
  -v fairweather-config:/home/fairweather/.config \
  -v fairweather-cache:/home/fairweather/.cache \
  ghcr.io/lord3nd3r/fairweather:latest
```

If your X server uses a different authority file, check `echo $XAUTHORITY` and
mount that file instead. If the display connection is refused, allowing local
connections for the current session with `xhost +local:` is an alternative
(it loosens access control for local clients until you log out).

## Run on Wayland

```bash
docker run --rm \
  -e XDG_RUNTIME_DIR=/tmp \
  -e WAYLAND_DISPLAY="${WAYLAND_DISPLAY:-wayland-0}" \
  -e QT_QPA_PLATFORM=wayland \
  -v "$XDG_RUNTIME_DIR/${WAYLAND_DISPLAY:-wayland-0}:/tmp/${WAYLAND_DISPLAY:-wayland-0}" \
  -v fairweather-config:/home/fairweather/.config \
  -v fairweather-cache:/home/fairweather/.cache \
  ghcr.io/lord3nd3r/fairweather:latest
```

The container runs as user `fairweather` (UID 1000). The Wayland socket is owned
by your desktop user, so if your UID is not 1000, add `--user "$(id -u):$(id -g)"`
and use writable named volumes (as above) or bind-mount host directories you own.

## Settings and cache

The named volumes `fairweather-config` and `fairweather-cache` keep saved
locations, settings, daily weather logs, and cached map tiles between runs.
Without them, settings are lost when the container exits. To share the settings
of a native installation instead, bind-mount your host directories, for example
`-v "$HOME/.config/Fairweather:/home/fairweather/.config/Fairweather"`.

## Passing options

Arguments after the image name are passed to Fairweather:

```bash
docker run --rm -e DISPLAY -v /tmp/.X11-unix:/tmp/.X11-unix:ro \
  ghcr.io/lord3nd3r/fairweather:latest --map-view us

# Print the version without a display
docker run --rm -e QT_QPA_PLATFORM=offscreen ghcr.io/lord3nd3r/fairweather:latest --version
```

## Limitations

- The window appears on the host desktop, but desktop integration such as the
  system tray icon, desktop notifications, and the host theme may not work the
  same way as a native installation, because the container is not connected to
  the host session bus by default.
- The image is `linux/amd64` only.

## Publishing

`.github/workflows/release.yml` builds the image when a version tag (`v*`) is
pushed, publishes it to `ghcr.io/lord3nd3r/fairweather` tagged with the version
(for example `0.2.2` and `v0.2.2`) and `latest`, and attaches
`fairweather-<version>-docker-amd64.tar.gz` to the GitHub Release (listed in
`SHA256SUMS.txt`). `.github/workflows/ci.yml` builds the image on every push and
pull request without publishing it.
