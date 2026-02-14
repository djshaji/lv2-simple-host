# LV2 Host Application - Implementation Guide

## File Structure

```
/home/djshaji/projects/ardour/
├── lv2_simple_host.h           # Library header - type definitions and API
├── lv2_simple_host.cpp         # Library implementation - LV2 hosting logic
├── lv2_host.cpp                # Host application - interactive CLI
├── lv2_example.cpp             # Simple example demonstrating library usage
├── Makefile                    # Build configuration
├── LV2_HOST_README.md          # User guide (this file location)
├── lV2_SIMPLE_HOST_README.md   # Library API documentation
├── BUILD_STATUS.md             # Build information and status
└── liblv2_simple_host.{so,a}   # Compiled library (shared/static)
```

## Code Organization

### lv2_host.cpp Structure

```cpp
// 1. PluginHost Class (main component)
class PluginHost {
    // Core methods
    - load_plugin()              // Load plugin by URI
    - activate()                 // Activate for processing
    
    // Display methods
    - show_ports()              // Display port information
    - show_control_ranges()     // Display control ranges
    - set_default_controls()    // Set and display defaults
    - modify_control()          // Modify single control
    - summary()                 // Show plugin summary
};

// 2. Utility Functions
- print_help()                  // Display command help
- list_plugins()                // List available plugins
- split_command()               // Parse user input

// 3. Main Loop
- main()                        // Interactive command loop
```

## Plugin Loading Flow

```
user input "load <URI>"
    ↓
PluginHost::load_plugin(uri)
    ↓
LV2Plugin::load()
    ├─ Initialize Lilv world
    ├─ Find plugin by URI
    ├─ Initialize LV2 features
    │   ├─ URID Map/Unmap
    │   ├─ Options (buffer size, sample rate)
    │   ├─ Log interface
    │   └─ Worker thread support
    ├─ Instantiate plugin
    ├─ Discover ports
    │   ├─ Audio ports
    │   ├─ Control ports (with defaults)
    │   └─ Atom/Event ports
    └─ Connect control port buffers
    ↓
PluginHost::activate()
    ↓
lilv_instance_activate()
    ↓
Ready for parameter changes and audio processing
```

## Control Port Management

### Dual-Buffer System

```
Application Thread          LV2 Real-Time Thread
    ↓                              ↓
shadow_data[] ←─ (thread-safe) ─→ control_data[]
  (host side)                    (plugin side)

set_control():           run():
1. Modify shadow_data    1. Read control_data
2. On next run()         2. Process audio
   Copy to control_data  3. May modify output
```

### Default Values

```
Plugin instantiation
    ↓
lilv_port_get_range() gets default
    ↓
_shadow_data[i] = default
    ↓
get_control() returns current value
```

## Port Discovery Algorithm

```
For each port in plugin:
  ├─ Get port symbol/name
  ├─ Check port class
  │  ├─ Is Audio? → PORT_AUDIO flag
  │  ├─ Is Control? → PORT_CONTROL flag
  │  └─ Is Atom? → PORT_ATOM flag
  ├─ Check port direction
  │  ├─ Is Input? → PORT_INPUT flag
  │  └─ Is Output? → PORT_OUTPUT flag
  ├─ Get default value (if control)
  ├─ Connect buffer if control input
  └─ Store in _ports vector

Result: Categorized ports with known defaults
```

## LV2 Features Implementation

### URID Map Feature
Maps URIs to integers for efficient runtime use:
```
URIDMap
├─ map_uri(uri) → URID
├─ unmap_uri(urid) → uri
├─ Pre-mapped common URIs
│  ├─ Atom types (Float, Int, String, Path, URI, etc.)
│  ├─ Patch types (Set, Get, property, value)
│  └─ Buffer size options
└─ Callback for lilv_instance
```

### Options Feature
Communicates host capabilities:
```
LV2_Options_Option[] {
    buffer size: min/nominal/max
    sample rate: 44100.0
}
```

### Log Feature
Provides logging interface:
```
log_printf_cb()   → printf-style logging
log_vprintf_cb()  → va_list logging
```

### Worker Feature
Supports background thread processing:
```
LV2_Worker_Interface
├─ work()        → Background task
├─ work_response() → Send result back
└─ end_run()     → End of audio block
```

## Data Flow for Control Parameters

### Setting a Control Value

```
User: "set threshold 0.5"
  ↓
split_command() → ["set", "threshold", "0.5"]
  ↓
host.modify_control("threshold", 0.5)
  ↓
port_index("threshold") → port #10
  ↓
plugin.set_control(10, 0.5)
  ↓
_shadow_data[10] = 0.5
  ↓
(On next run())
_control_data[10] = _shadow_data[10]
  ↓
Engine reads _control_data[10] during processing
```

### Getting a Control Value

```
plugin.get_control(port):
  if (input port):
      return _shadow_data[port]  // Host's last write
  else:
      return _control_data[port]  // Plugin's last computation
```

## Port Information Display

```
show_ports()
  ↓
For each port (0 to num_ports):
  ├─ Determine type flags
  │  ├─ port.is_audio_port() → "Audio"
  │  ├─ port.is_control_port() → "Control" 
  │  └─ port.is_atom_port() → "Event/Atom"
  ├─ Determine direction
  │  ├─ port.is_input_port() → "Input"
  │  └─ port.is_output_port() → "Output"
  ├─ If control input:
  │  └─ Show current value
  └─ Print formatted line
```

## Error Handling

### Plugin Loading Failures

```
load_plugin(uri)
  ├─ lilv_world_new() fails
  │  └─ set_error("Failed to create Lilv world")
  ├─ Plugin not found in database
  │  └─ set_error("Plugin not found")
  ├─ lilv_plugin_instantiate() fails
  │  └─ set_error("Failed to instantiate plugin")
  └─ On error:
     ├─ Print to stderr
     ├─ Return false
     └─ Clean up resources
```

### Control Port Errors

```
modify_control(symbol, value):
  ├─ port_index(symbol) == UINT32_MAX
  │  └─ cerr: "Port not found"
  ├─ !is_control_port(port)
  │  └─ cerr: "Port is not a control port"
  └─ Otherwise:
     ├─ set_control(port, value)
     ├─ Display old→new value
     └─ Success
```

## Memory Management

```
PluginHost lifecycle:
  ↓
Constructor:
  _plugin = nullptr
  ↓
load_plugin():
  _plugin = new LV2Plugin(...)
  _plugin→load()
  ↓
Usage:
  modify_control() / show_ports() / etc.
  ↓
Destructor:
  if (_plugin):
      _plugin→deactivate()
      delete _plugin
```

## Extension Points

### Adding New Commands

```cpp
// In main() loop
else if (cmd[0] == "mycommand") {
    if (cmd.size() < 2) {
        cerr << "Usage: mycommand <arg>" << endl;
        continue;
    }
    host.my_method(cmd[1]);
}

// In PluginHost class
void my_method(const char* arg) {
    // Implementation
}
```

### Adding Plugin State

```cpp
// In PluginHost class
bool save_preset(const char* path) {
    return _plugin->save_state(path);
}

bool load_preset(const char* path) {
    return _plugin->load_state(path);
}

// In main()
else if (cmd[0] == "save") {
    host.save_preset("/tmp/plugin.state");
}
```

### Adding Audio Processing

```cpp
// Create audio processing thread
void process_audio(const char* input_file, const char* output_file) {
    float buffer[512];
    
    while (read_audio(input_file, buffer, 512)) {
        _plugin->connect_audio_port(0, buffer);
        _plugin->run(512);
        write_audio(output_file, buffer, 512);
    }
}
```

## Performance Characteristics

### Time Complexity

- `load_plugin()`: O(P + N) where P = ports, N = features
- `show_ports()`: O(P) where P = ports
- `modify_control()`: O(1) - direct array access
- `get_control()`: O(1) - direct array access

### Space Complexity

- Library overhead: ~100 KB
- Per-plugin overhead: ~10-50 KB (depends on port count)
- Control buffers: 2 × (num_control_ports × sizeof(float))

### Real-Time Safety

- Parameter changes use dual-buffer (lock-free)
- No memory allocations in audio path
- No dynamic control port discovery during run()

## Testing Considerations

### Test Scenarios

1. **Plugin Loading**
   - Valid URI → should load
   - Invalid URI → should fail gracefully
   - Already loaded → should allow re-load

2. **Control Management**
   - Valid port symbol → should modify
   - Invalid port symbol → should error
   - Out-of-range values → platform-dependent

3. **Port Discovery**
   - Count ports correctly
   - Classify port types correctly
   - Show default values accurately

4. **Edge Cases**
   - Plugin with 0 ports
   - Plugin with only audio ports
   - Plugin with only control ports
   - Multi-instance loading

## Debugging

### Enable Verbose Output

Add to lv2_host.cpp:
```cpp
#define DEBUG 1

#if DEBUG
#define DBG(fmt, ...) printf("[DEBUG] " fmt "\n", ##__VA_ARGS__)
#else
#define DBG(fmt, ...)
#endif
```

### Plugin Introspection

Use Lilv tools:
```bash
# List all plugins
lv2ls

# Get plugin info
lv2info http://calf.sourceforge.net/plugins/Compressor

# List plugin ports
lv2ls -a http://calf.sourceforge.net/plugins/Compressor
```

## Build Variants

```bash
# Debug build with symbols
make clean && make BUILD=debug host

# Release build (default)
make clean && make host

# Static linking
make host-static

# With address sanitizer
CXXFLAGS="-O1 -g -fsanitize=address" make host
```

## Integration with Larger Projects

The host can be integrated as:

1. **Standalone tool**: Use `lv2_host` binary
2. **C++ library**: Link against `liblv2_simple_host`
3. **Plugin chain**: Create multiple hosts
4. **Audio processor**: Extend with file I/O
5. **Real-time system**: Integrate with JACK/ALSA

---

This implementation demonstrates a practical LV2 host that showcases:
- Proper LV2 plugin instantiation and initialization
- Safe parameter management with dual-buffer architecture
- Feature implementation for production audio use
- Clean C++ API for plugin hosting
- Interactive user interface for exploration

See [LV2_HOST_README.md](LV2_HOST_README.md) for user documentation.
