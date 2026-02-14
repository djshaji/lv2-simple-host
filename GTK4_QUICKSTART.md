# LV2 GTK4 Host - Quick Start Guide

**Get up and running in 5 minutes!**

## 1. Install Dependencies (2 minutes)

### Ubuntu/Debian
```bash
sudo apt update
sudo apt install libgtk-4-dev liblilv-dev lv2-dev build-essential pkg-config
```

### Fedora/RHEL
```bash
sudo dnf install gtk4-devel lilv-devel lv2-devel gcc-c++ pkg-config
```

### Arch Linux
```bash
sudo pacman -S gtk4 lilv lv2 base-devel
```

### macOS (Homebrew)
```bash
brew install gtk4 lilv lv2 pkg-config
```

## 2. Build the Application (1 minute)

```bash
cd /home/djshaji/projects/lv2_simple_host

# Check dependencies
make check-deps

# Build GTK4 host
make gtk4-host
```

✓ You should see: `Built GTK4 host: lv2_gtk4_host`

## 3. Run the Application (instant!)

```bash
# Option A: Direct
export LD_LIBRARY_PATH=.:$LD_LIBRARY_PATH
./lv2_gtk4_host

# Option B: Via Makefile (recommended)
make run-gtk4-host
```

A window titled "LV2 Plugin Host" should appear.

## 4. Load Your First Plugin (1 minute)

1. **Select a plugin:**
   - Click the dropdown showing "Plugin: [▼ Select...]"
   - Choose any available plugin (try "Calf" if available)

2. **Load it:**
   - Click the "Load" button
   - Wait ~50ms for plugin to instantiate

3. **Explore:**
   - **Info tab** → View plugin details
   - **Controls tab** → Adjust parameters with sliders
   - **Ports tab** → See audio/control ports
   - **State tab** → Save/load configurations

## Common Tasks

### Find Available Plugins
```bash
lv2ls  # List all plugins on system
```

### Load a Specific Plugin
1. Open GTK4 Host application
2. Find plugin in dropdown
3. Click Load

### Adjust a Parameter
1. Go to **Controls** tab
2. Drag slider for desired parameter
3. Watch value update in real-time

### Save Your Configuration
1. Adjust parameters to your liking
2. Go to **State** tab
3. Enter a directory path: `/tmp/my_preset_name`
4. Click "Save State"

### Load Saved Configuration
1. Select same plugin
2. Go to **State** tab
3. Enter same directory path
4. Click "Load State"

### Refresh Plugin List
Click the "Refresh" button next to Load button.

## Keyboard Navigation

| Key | Action |
|-----|--------|
| `Tab` | Move between controls |
| `Shift+Tab` | Move backwards |
| `Enter` | Activate button |
| `↑ / ↓` | Adjust slider value |
| `Ctrl+Q` | Quit application |

## UI Overview

```
┌────────────────────────────────────────────┐
│ LV2 Plugin Host                      [_][▢][×]│
├────────────────────────────────────────────┤
│ Plugin: [Calf Compressor    ▼][Load][Ref] │
├──────────┬─────────────────┬──────────┬─────┤
│ Info     │ Controls        │ Ports    │State │
├──────────┼─────────────────┼──────────┼─────┤
│ Name:    │ threshold       │ [0] in_l │ Dir: │
│ Calf...  │ ▭▭▭▭▭ [0.12]  │ [1] in_r │ /...│
│          │                 │ [2] out_l│ [Save]│
│ URI:     │ ratio           │ [3] out_r│ [Load]│
│ http...  │ ▭▭▭ [2.00]     │          │      │
│          │                 │          │      │
│ Ports:22 │ ...more...      │ ...      │      │
│ Latency: │                 │          │      │
│ 256 samp │                 │          │      │
└──────────┴─────────────────┴──────────┴─────┘
```

## Troubleshooting

### "GTK4 not found"
```bash
# Install GTK4 development files
sudo apt install libgtk-4-dev

# Rebuild
make clean && make gtk4-host
```

### "Plugin fails to load"

Check if plugin is installed:
```bash
lv2ls | grep CompressorName
```

If not listed, install the plugin package.

### "libgtk-4.so not found"
```bash
# Set library path
export LD_LIBRARY_PATH=/usr/lib/x86_64-linux-gnu:$LD_LIBRARY_PATH
make run-gtk4-host
```

### "Error: Plugin not found"
- Plugin removed from system
- Try clicking "Refresh" button
- Or verify with `lv2ls`

### "State save failed"
- Directory doesn't exist → Create it: `mkdir -p /path/to/dir`
- Permission denied → Check: `chmod u+w /path/to/dir`
- Plugin doesn't support state → Not all plugins have state support

## Tips & Tricks

### 💡 Working with Presets

```bash
# Create a presets directory
mkdir -p ~/.lv2_presets

# In GTK Host:
# Enter: /home/user/.lv2_presets/vocal_comp_preset
# Save State

# Later, load same path to restore
```

### 💡 Testing Multiple Plugins

- Use Refresh button after installing new plugins
- Switch plugins via dropdown without restarting
- Each plugin loads independently

### 💡 Finding Plugin URIs

```bash
# See all plugin URIs
lv2ls

# See details about a plugin
lv2info http://calf.sourceforge.net/plugins/Compressor
```

### 💡 Batch Testing

Create a script to test plugins:
```bash
#!/bin/bash
export LD_LIBRARY_PATH=.:$LD_LIBRARY_PATH

for plugin in $(lv2ls); do
    echo "Testing: $plugin"
    ./lv2_gtk4_host &
    PID=$!
    sleep 2
    kill $PID
done
```

## Next: Explore More

1. **Try different plugins:**
   - Calf Studio Gear (audio effects)
   - SITS (saturation)
   - LinuxDSP (professional)

2. **Experiment with parameters:**
   - Load compressor
   - Adjust threshold, ratio, attack, release
   - Save as preset

3. **Inspect port structure:**
   - Go to Ports tab
   - See which ports are Audio vs Control
   - Note the indices

4. **Learn the code:**
   - Read `GTK4_ARCHITECTURE.md`
   - Study `lv2_gtk4_host.cpp`
   - Reference `API_DOCUMENTATION.md`

## Common Commands Reference

```bash
# Build
make gtk4-host          # Build GTK4 host only
make all                # Build everything
make clean              # Clean build

# Run
make run-gtk4-host      # Build and run
./lv2_gtk4_host         # Run directly (set LD_LIBRARY_PATH first)

# Help
make info               # Show all targets
make check-deps         # Check dependencies
make help               # Same as info

# Debug
make BUILD=debug all    # Build with debug symbols
gdb ./lv2_gtk4_host    # Debug with GDB
```

## Getting Help

**Something not working?**

1. Check `make check-deps` output
2. Read `GTK4_HOST_README.md` (full user guide)
3. Check `GTK4_ARCHITECTURE.md` (if developing)
4. Verify plugin exists: `lv2ls | grep <name>`
5. Check error message carefully

**Want to extend it?**

1. Read `GTK4_ARCHITECTURE.md`
2. Study component classes
3. Follow existing patterns
4. Compile with `make gtk4-host`

## You're Ready! 🎉

```bash
make run-gtk4-host
```

**Happy plugin hosting!** 🎵

---

**Next:** Read [GTK4_HOST_README.md](GTK4_HOST_README.md) for comprehensive guide.
