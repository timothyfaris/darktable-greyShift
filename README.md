# darktable-greyShift

A color balancing module for [darktable](https://www.darktable.org/) that neutralizes color casts by sampling tonal ranges across R, G, B channels and luminance.

## Algorithm

The module samples pixels across three tonal ranges (shadows, midtones, highlights) based on perceptual luminance (BT.709 coefficients). For each range, it:

1. Calculates average R, G, B values of pixels in that luminance band
2. Computes deviation from neutral gray (where R=G=B)
3. Samples luminance independently and calculates luminance offset
4. Averages offsets across all three tonal ranges
5. Applies inverse correction scaled by a user-controlled strength parameter

## Installation

### Prerequisites

```bash
# Ubuntu/Debian
sudo apt-get install build-essential cmake git intltool libgtk-3-dev libxml2-dev \
  libsqlite3-dev libjpeg-dev libraw-dev libtiff5-dev libcurl4-openssl-dev \
  libdbus-1-dev libflickcurl-dev libglib2.0-dev libgphoto2-dev liblensfun-dev \
  liblua5.3-dev libpugixml-dev libsoup2.4-dev libwebp-dev libopenexr-dev \
  libavif-dev libheif-dev librcsi-dev libcolord-gtk-dev libcolord-dev \
  libomp-dev librsvg2-dev libsoup-3.0-dev
```

### Build darktable (first time only)

```bash
git clone --recurse-submodules https://github.com/darktable-org/darktable.git
cd darktable
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j$(nproc)
```

### Add greyShift module

#### 1. Copy the source file

```bash
cp greyShift.c /path/to/darktable/src/iop/
```

#### 2. Add to CMakeLists.txt

In `src/iop/CMakeLists.txt`, find where modules are added and add:

```cmake
add_iop(greyshift "greyshift.c")
```

#### 3. Register in iop_order.c

In `src/common/iop_order.c`, add entries:

**As an array entry (find similar entries and add before `colorbalance`):**
```c
{ {41.5f }, "greyshift", 0},
```

**As _insert_before calls (add before colorbalance/colorbalancergb):**
```c
_insert_before(iop_order_list, "colorbalance", "greyshift");
_insert_before(iop_order_list, "colorbalancergb", "greyshift");
```

#### 4. Rebuild

```bash
cd build
make greyshift
make -j$(nproc)
```

### Usage

1. Open darktable: `./bin/darktable`
2. In darkroom, search for `greyShift` in the modules panel to reveal the module if it is not already visible in your current layout
3. Add it to favorites by pressing `f` when hovering over the module if you want quicker access later

## WSL Notes

When running darktable under WSL/WSLg, Wayland can fail with a protocol error. The most reliable launch sequence is:

```bash
cd /home/$USER/darktable/build
export LD_LIBRARY_PATH=/home/$USER/darktable/build/lib:$LD_LIBRARY_PATH
unset WAYLAND_DISPLAY
export XDG_SESSION_TYPE=x11
export GDK_BACKEND=x11
./bin/darktable
```

If you want to carry the workaround in your local darktable source tree, add the WSL/X11 fallback before GTK startup in these files:

- `src/common/darktable.c`
- `src/generate-cache/main.c`
- `src/chart/main.c`

The fallback should only activate on Linux under WSL, only when both `WAYLAND_DISPLAY` and `DISPLAY` are present, and only when `GDK_BACKEND` is not already set by the user.

## Parameters

- **strength**: Correction strength (0 = none, 1 = full)
- **shadows range**: Min/max luminance values for shadows sampling
- **midtones range**: Min/max luminance values for midtone sampling  
- **highlights range**: Min/max luminance values for highlights sampling
- **channel weights**: Relative weight of R, G, B, and luminance channels

## Building on Windows (WSL)

See [BUILD_WSL.md](BUILD_WSL.md) for Windows Subsystem for Linux build instructions.

## License

GPL-3.0+


