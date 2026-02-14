# Quick Start: JACK Audio Support for LV2 GTK4 Host

## What Was Added

✅ **JACK Audio Support** - Real-time audio I/O for LV2 plugins
- Automatic connection to JACK audio server
- Dynamic port creation per plugin
- Auto-connect to first available audio ports
- Real-time processing in JACK thread

## Quick Start (5 minutes)

### 1. Start JACK Audio Server

**Option A: Using qjackctl (GUI)**
```bash
qjackctl
# Click "Start" button
```

**Option B: Command line**
```bash
jackd -d alsa -r 48000 -p 256
# Or with PulseAudio:
jackd -d pulse
```

### 2. Run the LV2 Host

```bash
cd /home/djshaji/projects/lv2_simple_host
LD_LIBRARY_PATH=. ./lv2_gtk4_host
```

### 3. Load a Plugin

1. Click "Refresh" to discover plugins
2. Select a plugin from the dropdown
3. Click "Load"
4. Check the JACK status bar - should show connection info

### 4. Verify Audio Connection

```bash
# See JACK ports created
jack_lsp | grep lv2-host

# Example output:
# lv2-host:audio_in
# lv2-host:audio_out
```

### 5. Test Audio

**Using a sine wave generator:**
```bash
# In another terminal, generate test audio
jackd -P 60 &
sine_osc 440 | jack_client netsend --server default
```

**Or use any audio application connected to JACK:**
- Audacity (with JACK output)
- JACK-compatible browsers
- DAWs (Ardour, REAPER, etc.)

## UI Status Display

The host now shows JACK status at the top:

```
JACK: Connected to JACK
```

Or for errors:

```
JACK: JACK server is not running
JACK: Failed to connect to JACK
```

## Build Configuration

```bash
# Verify JACK is detected
make check-deps

# Build with JACK support
make gtk4-host

# Check build info
make info
```

Expected output shows:
```
HAS_JACK = 1
```

## How It Works

### Automatic Flow

1. **User loads plugin** → "Load" button clicked
2. **Host discovers plugin structure**
   - Finds all audio ports
   - Gets plugin audio port count
3. **JACK client creates ports**
   - Creates input/output ports
   - Names them: `lv2-host:audio_in`, `lv2-host:audio_out`
4. **Auto-connect triggers**
   - Scans JACK for system ports
   - Connects plugin input from `system:capture_1`
   - Connects plugin output to `system:playback_1`
5. **Real-time audio processing**
   - Audio buffers from JACK
   - Plugin processes in real-time
   - Output sent back to JACK

### Architecture

```
Audio Device
     ↓
system:capture_1 (JACK)
     ↓
lv2-host:audio_in (JACK)
     ↓
[LV2 Plugin Processing]
     ↓
lv2-host:audio_out (JACK)
     ↓
system:playback_1 (JACK)
     ↓
Audio Device
```

## Files Changed

### Code Files
- **lv2_gtk4_host.h** - Added JackClient class definition
- **lv2_gtk4_host.cpp** - Added JACK implementation (150+ lines)
- **Makefile** - Added JACK detection and flags

### Documentation
- **JACK_AUDIO_SUPPORT.md** - Complete guide (400+ lines)
- **JACK_BUILD_SUMMARY.md** - Build details

## Compile & Run Commands

```bash
# One-time setup
cd /home/djshaji/projects/lv2_simple_host

# Build
make gtk4-host

# Run (in one terminal)
jackd -d alsa -r 48000 -p 256 &
sleep 2
LD_LIBRARY_PATH=. ./lv2_gtk4_host
```

## Troubleshooting

### JACK Server Not Running
```bash
# Start it first
jackd -d alsa -r 48000 -p 256
```

### No Audio Ports Visible
```bash
# Check JACK ports
jack_lsp

# Check for lv2-host ports
jack_lsp | grep lv2-host

# If none, try loading a plugin again
```

### Manual Port Connection
```bash
# If auto-connect doesn't work
jack_connect system:capture_1 'lv2-host:audio_in'
jack_connect 'lv2-host:audio_out' system:playback_1
```

### Audio Dropouts (Xruns)
- Increase JACK buffer size: `-p 512`
- Disable CPU frequency scaling
- Run with real-time priority

## Performance

- **Latency**: ~5-20ms (depends on JACK buffer size)
- **CPU**: Minimal overhead
- **Stability**: Handled by JACK real-time scheduler
- **Quality**: 32-bit float audio processing

## What's Supported

✅ **Working Fully:**
- Auto-connect to system audio
- Real-time audio processing
- Multiple audio ports (in/out)
- Status display
- Error handling

🔄 **Future Enhancements:**
- MIDI support
- Connection visualization
- Manual port selection
- Multiple plugin chains

## Next Steps

1. **Test with a simple plugin** - Try a volume or EQ plugin first
2. **Check latency** - Adjust JACK settings if needed
3. **Monitor XRUNS** - Look for "XRUN" in qjackctl if audio stutters
4. **Save state** - Use the "State" tab to save/load plugin settings

## More Info

See **JACK_AUDIO_SUPPORT.md** for:
- Installation on different distros
- Advanced workflows
- Architecture details
- Full API documentation
- Example use cases

## Executable

```bash
# Built executable
ls -lh lv2_gtk4_host
# Should show: 110K (with JACK support)

# Verify JACK library linked
ldd lv2_gtk4_host | grep jack
# Should show: libjack.so
```

---

**Status**: ✅ Ready to use with JACK audio!

Start JACK, run the host, load a plugin, and enjoy real-time LV2 audio processing! 🎵🎛️
