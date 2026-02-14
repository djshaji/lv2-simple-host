# JACK Audio Support for LV2 GTK4 Host

## Overview

The LV2 GTK4 Host now includes **full JACK audio support** for real-time audio I/O. When JACK is available on your system, the host automatically:

1. **Connects to the JACK audio server**
2. **Creates audio ports** for each audio input/output in the loaded LV2 plugin
3. **Auto-connects** to the first available JACK ports (system capture/playback)
4. **Processes audio** in real-time through the plugin

## Features

### Automatic Port Creation
When you load a plugin, the host automatically creates corresponding JACK ports:
- **Input ports**: Named `lv2-host:audio_<symbol>_in` for each audio input
- **Output ports**: Named `lv2-host:audio_<symbol>_out` for each audio output

### Auto-Connection
The host attempts to automatically connect:
- **First input port** → System capture (microphone/line-in)
- **First output port** → System playback (speakers/headphones)

You can see the connection status in the UI:
```
JACK: Connected to JACK
JACK: Created input port: audio_in
JACK: Created output port: audio_out
JACK: Auto-connected system:capture_1 -> lv2-host:audio_in
JACK: Auto-connected lv2-host:audio_out -> system:playback_1
```

### Real-Time Processing
Audio processing happens in the JACK process callback with:
- **Zero configuration delay** - No additional buffering
- **Sample-accurate timing** - Synchronized with JACK
- **Low latency** - Depends on your JACK buffer size

## Requirements

### System Dependencies

Install JACK development libraries:

**Fedora/RHEL:**
```bash
sudo dnf install jack-audio-connection-kit-devel
```

**Ubuntu/Debian:**
```bash
sudo apt install libjack-jackd2-dev
```

**macOS (Homebrew):**
```bash
brew install jack
```

### Running JACK Server

Before using the host with JACK, start the JACK server:

```bash
# Using qjackctl (GUI)
qjackctl

# Or using jackd (command line)
jackd -d alsa -d hw:0 -r 48000 -p 256

# Or using PulseAudio bridge
jackd -d pulse
```

## Usage

### Building with JACK Support

```bash
# Check if JACK is available
make check-deps

# Build with JACK (automatic if JACK is installed)
make gtk4-host

# Run the host
LD_LIBRARY_PATH=. ./lv2_gtk4_host
```

### Basic Workflow

1. **Start JACK server** (see "Running JACK Server" above)
2. **Launch the host:**
   ```bash
   LD_LIBRARY_PATH=. ./lv2_gtk4_host
   ```
3. **Load a plugin** from the dropdown list and click "Load"
4. **Check JACK connections** in qjackctl or with:
   ```bash
   jack_lsp
   ```
5. **Audio flows** automatically through the plugin

### Manual Port Connection

If auto-connection doesn't find suitable ports, you can manually connect:

**Using qjackctl:**
- Open the "Connections" window
- Drag connections between `lv2-host` ports and audio sources/destinations

**Using command line:**
```bash
# List available ports
jack_lsp

# Connect manually
jack_connect system:capture_1 lv2-host:audio_in
jack_connect lv2-host:audio_out system:playback_1
```

## Architecture

### JackClient Class

The JACK integration is encapsulated in the `JackClient` class:

```cpp
class JackClient {
public:
    bool init();                              // Connect to JACK server
    bool connect_plugin(LV2Plugin* plugin);   // Setup ports for plugin
    void disconnect();                        // Cleanup
    bool is_connected() const;                // Check connection status
    
private:
    int process(jack_nframes_t nframes);      // Real-time callback
    void auto_connect_ports();                // Auto-connect logic
};
```

### Audio Flow

```
JACK Input Ports -> Plugin Input Ports
                    [LV2 Plugin Processing]
                 -> Plugin Output Ports -> JACK Output Ports
```

### Real-Time Processing

The `process()` callback:

1. **Gets input buffers** from JACK ports
2. **Connects buffers** to LV2 plugin audio ports
3. **Runs the plugin** for the current block
4. **Output data** is automatically available at JACK output ports

### Thread Safety

- **Real-time thread**: JACK process callback (non-blocking)
- **UI thread**: GTK event loop
- **Control changes**: Queued through atomic variables (dual-buffer pattern)

## Compilation Flags

When JACK is available, the host is compiled with:

```
-DENABLE_JACK        # Enables JACK support code
-ljack               # Links against libjack
```

You can build without JACK support by removing the `libjack-dev` package:
```bash
# The host will still build, but without JACK audio functionality
sudo apt remove libjack-jackd2-dev
make clean
make gtk4-host
```

## Troubleshooting

### "JACK server is not running"

**Solution:** Start JACK first:
```bash
jackd -d alsa -d hw:0 -r 48000 -p 256
```

### No audio is being processed

1. Check connections in qjackctl
2. Verify plugin has audio ports:
   ```bash
   jack_lsp | grep lv2-host
   ```
3. Check JACK console for errors

### Auto-connection didn't work

The auto-connect logic looks for ports containing "capture" and "playback". If your JACK setup uses different naming:
- Manually connect in qjackctl
- Or report the port naming scheme for improvement

### Plugin crashes or produces noise

1. Check plugin compatibility with LV2 spec
2. Ensure buffer sizes match between JACK and host
3. Try different JACK settings (buffer size, sample rate)

### Performance Issues / Xruns (Jack dropout)

- Reduce JACK buffer size: `-p 128` (lower = lower latency)
- Increase buffer size: `-p 512` or `-p 1024` (higher = better stability)
- Disable CPU frequency scaling
- Run with real-time priority (if JACK allows)

## Example Workflows

### Echo/Reverb Plugin

```bash
# 1. Start JACK
jackd -d alsa -d hw:0 -r 48000 -p 256

# 2. Launch host
LD_LIBRARY_PATH=. ./lv2_gtk4_host

# 3. Load a reverb plugin

# 4. Adjust controls in the "Controls" tab

# Audio from microphone → Reverb → Speakers
```

### EQ Plugin Chain

```bash
# 1. Start JACK
jackd -d alsa -d hw:0

# 2. Connect input from music player instead of capture:
jack_disconnect system:capture_1 lv2-host:audio_in
jack_connect mpv:output_FL lv2-host:audio_in

# 3. Load EQ plugin and adjust

# Audio flow: Music Player → EQ → Speakers
```

### Save/Restore State

```bash
# 1. Create a state directory
mkdir -p ~/lv2_plugin_state

# 2. In the host, set "State Directory" to ~/lv2_plugin_state

# 3. Configure plugin and click "Save State"

# 4. Later: Load the state to restore settings
```

## Implementation Details

### Port Creation Algorithm

For each port in the LV2 plugin:
1. Check if it's an audio port
2. If input: Create `JackPortIsInput` port
3. If output: Create `JackPortIsOutput` port  
4. Register port name as: `audio_<symbol>`

### Auto-Connect Algorithm

1. Get all available JACK ports
2. Filter for external audio ports (containing "capture" or "playback")
3. Skip internal ports (containing "lv2-host")
4. For first input port: Connect from system capture
5. For first output port: Connect to system playback

### Real-Time Priority

The host runs the LV2 plugin in the JACK real-time thread. JACK handles scheduler priority automatically.

## Future Enhancements

Possible future improvements:
- MIDI support through JACK
- Automatic reconnection on server restart
- Port connection visualization
- Plugin hosting multiple channels
- JACK transport sync (time/beats)

## References

- [JACK Audio Connection Kit](https://jackaudio.org/)
- [LV2 Audio Plugin Specification](https://lv2plug.in/)
- [JACK Client API](https://jackaudio.org/api/)
- [Fedora JACK Documentation](https://docs.fedoraproject.org/en-US/quick-docs/using-jack/)

## Support

For issues or feature requests related to JACK audio support:
1. Check the troubleshooting section above
2. Verify JACK is running correctly
3. Test with a simple plugin first
4. Check console output for error messages
