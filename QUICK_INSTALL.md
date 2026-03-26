# greyShift for darktable

A color balancing module that neutralizes color casts by sampling tonal ranges across R, G, B, and luminance channels.

## Quick Install

1. **Install darktable** (if not already)
   - Ubuntu/Debian: `sudo apt install darktable`
   - Or download from https://darktable.org

2. **Copy the module**
   ```bash
   cp libgreyshift.so ~/.config/darktable/plugins/
   ```

3. **Restart darktable**

4. **Find the module**
   - In darkroom, search for `greyShift` in the modules panel if it is not already visible in your current layout
   - Press `f` to add it to favorites for quicker access next time

## Uninstallation

```bash
rm ~/.config/darktable/plugins/libgreyshift.so
```

## For Developers

To build from source, see `BUILD_WSL.md`

