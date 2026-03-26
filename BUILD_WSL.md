# Building on Windows Subsystem for Linux (WSL)

This guide explains how to build darktable with the greyShift module on WSL Ubuntu.

## Prerequisites

Enable WSL and install Ubuntu from Microsoft Store, then:

```bash
sudo apt update && sudo apt upgrade -y
sudo apt install build-essential cmake git
```

## Install darktable dependencies

```bash
sudo apt install \
  intltool libgtk-3-dev libxml2-dev libsqlite3-dev libjpeg-dev \
  libraw-dev libtiff-dev libcurl4-openssl-dev libdbus-1-dev \
  libflickcurl-dev libglib2.0-dev libgphoto2-dev liblensfun-dev \
  liblua5.3-dev libpugixml-dev libsoup2.4-dev libwebp-dev \
  libopenexr-dev libavif-dev libheif-dev librcsi-dev \
  libcolord-gtk-dev libcolord-dev libomp-dev librsvg2-dev \
  libsoup-3.0-dev
```

## Clone and build darktable

```bash
cd ~
git clone --recurse-submodules https://github.com/darktable-org/darktable.git
cd darktable
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j$(nproc)
```

## Add greyShift module

### 1. Copy source
```bash
cp /path/to/greyShift.c src/iop/
```

### 2. Edit CMakeLists.txt
```bash
nano src/iop/CMakeLists.txt
# Add: add_iop(greyshift "greyshift.c")
```

### 3. Edit iop_order.c
```bash
nano src/common/iop_order.c
# Add array entries and _insert_before calls as documented in README.md
```

### 4. Rebuild module
```bash
make greyshift
make -j$(nproc)
```

## Run darktable

Use this launch sequence under WSL/WSLg to avoid the Wayland protocol error seen on some systems:

```bash
cd /home/$USER/darktable/build
export LD_LIBRARY_PATH=/home/$USER/darktable/build/lib:$LD_LIBRARY_PATH
unset WAYLAND_DISPLAY
export XDG_SESSION_TYPE=x11
export GDK_BACKEND=x11
./bin/darktable
```

## Optional WSL display patch

If you want the workaround in source instead of only at launch time, add a WSL-specific GTK backend fallback before GTK initialization in:

- `src/common/darktable.c`
- `src/generate-cache/main.c`
- `src/chart/main.c`

The fallback should:

- do nothing if `GDK_BACKEND` is already set
- only activate when both `WAYLAND_DISPLAY` and `DISPLAY` are present
- only activate under WSL
- set `GDK_BACKEND=x11` before `gtk_init()` or `gtk_init_check()`

## Tips

- Use Windows Terminal or VS Code Remote WSL for best experience
- Set XMP storage to "never" in darktable preferences to avoid permission issues
- Access Windows files via /mnt/c/

