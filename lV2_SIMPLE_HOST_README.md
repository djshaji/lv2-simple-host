# LV2 Simple Host Library

A lightweight, standalone C++ library for hosting LV2 audio plugins, extracted and simplified from Ardour's production-tested implementation.

## Features

- **Plugin Loading**: Discover and instantiate LV2 plugins
- **Control Parameters**: Get/set control port values with thread-safe dual-buffer system
- **Properties**: Support for complex types (PATH, STRING, URI) via LV2 Patch extension
- **Audio Processing**: Connect and process audio through plugins
- **State Management**: Save and restore plugin state
- **LV2 Features**: Implements URID Map, Options, State, Worker extensions
- **Type Safety**: Variant type system supporting 10 data types

## Dependencies

```bash
# Ubuntu/Debian
sudo apt-get install liblilv-dev lv2-dev

# Arch Linux
sudo pacman -S lilv lv2

# macOS
brew install lilv lv2
```

## Building

### Using Make

```bash
# Build the library
make lib

# Build examples
make example

# Build everything
make all

# Clean
make clean
```

### Manual Compilation

```bash
# Compile library
g++ -c lv2_simple_host.cpp -o lv2_simple_host.o -std=c++11 -fPIC \
    $(pkg-config --cflags lilv-0)

# Create shared library
g++ -shared -o liblv2_simple_host.so lv2_simple_host.o \
    $(pkg-config --libs lilv-0) -lstdc++ -lm

# Create static library
ar rcs liblv2_simple_host.a lv2_simple_host.o

# Build example
g++ lv2_example.cpp -o lv2_example -std=c++11 \
    -L. -l:liblv2_simple_host.so \
    $(pkg-config --cflags --libs lilv-0) -lm

# Run example
LD_LIBRARY_PATH=. ./lv2_example
```

## Quick Start

```cpp
#include "lv2_simple_host.h"
using namespace LV2SimpleHost;

// Initialize
LV2Plugin plugin("http://plugin.uri", 44100.0, 512);
if (!plugin.load()) {
    // Handle error
    return;
}

plugin.activate();

// Set control parameter
uint32_t gain_port = plugin.port_index("gain");
plugin.set_control(gain_port, 0.5f);

// Set PATH property (e.g., sample file)
Variant file_path(Variant::PATH, "/path/to/sample.wav");
plugin.set_property("http://plugin.uri/sample", file_path);

// Process audio
float input[512], output[512];
plugin.connect_audio_port(0, input);
plugin.connect_audio_port(1, output);
plugin.run(512);

plugin.deactivate();
```

## API Overview

### Core Classes

#### `LV2Plugin` - Main plugin host class

```cpp
LV2Plugin(const char* uri, double sample_rate, uint32_t buffer_size);

bool load();                      // Load and instantiate plugin
void activate();                  // Activate plugin
void deactivate();                // Deactivate plugin
void run(uint32_t sample_count);  // Run plugin processing

// Port information
uint32_t num_ports();
const char* port_symbol(uint32_t port);
uint32_t port_index(const char* symbol);
bool is_audio_port(uint32_t port);
bool is_control_port(uint32_t port);
bool is_input_port(uint32_t port);
bool is_output_port(uint32_t port);

// Control parameters (float values)
void set_control(uint32_t port, float value);
float get_control(uint32_t port);

// Properties (complex types)
void set_property(const char* uri, const Variant& value);
Variant get_property(const char* uri);
bool has_property(const char* uri);

// Audio connections
void connect_audio_port(uint32_t port, float* buffer);

// State persistence
bool save_state(const char* dir);
bool load_state(const char* dir);

// Information
const char* name();
const char* uri();
const char* last_error();
```

#### `Variant` - Type-safe value container

Supported types:
- `NOTHING` - Empty/unset
- `BEATS` - Musical time
- `BOOL` - Boolean
- `DOUBLE` - 64-bit float
- `FLOAT` - 32-bit float
- `INT` - 32-bit integer
- `LONG` - 64-bit integer
- `PATH` - File system path
- `STRING` - Text string
- `URI` - URI/URL

```cpp
// Construction
Variant v1(Variant::FLOAT, 0.5f);
Variant v2(Variant::PATH, "/path/to/file");
Variant v3(Variant::STRING, "Hello");

// Type checking
if (v1.type() == Variant::FLOAT) {
    float value = v1.get_float();
}

// Getters for each type
bool get_bool();
float get_float();
double get_double();
int32_t get_int();
int64_t get_long();
const char* get_path();
const char* get_string();
const char* get_uri();
```

### Utility Functions

```cpp
// World management
LilvWorld* init_lv2_world();
void free_lv2_world(LilvWorld* world);

// Plugin discovery
std::vector<std::string> get_plugin_list(LilvWorld* world);
std::string get_plugin_name(LilvWorld* world, const char* uri);
```

## Examples

### 1. List All Plugins

```cpp
LilvWorld* world = init_lv2_world();
std::vector<std::string> plugins = get_plugin_list(world);

for (const auto& uri : plugins) {
    std::string name = get_plugin_name(world, uri.c_str());
    std::cout << name << " (" << uri << ")" << std::endl;
}

free_lv2_world(world);
```

### 2. Process Audio

```cpp
LV2Plugin plugin("http://plugin.uri", 44100.0, 512);
plugin.load();
plugin.activate();

float input[512], output[512];
// Fill input buffer...

plugin.connect_audio_port(0, input);
plugin.connect_audio_port(1, output);
plugin.run(512);

plugin.deactivate();
```

### 3. Set Complex Properties

```cpp
// File path
Variant sample(Variant::PATH, "/samples/kick.wav");
plugin.set_property("http://plugin/sample", sample);

// String parameter
Variant name(Variant::STRING, "My Preset");
plugin.set_property("http://plugin/name", name);

// URI reference
Variant preset(Variant::URI, "http://plugin/presets/default");
plugin.set_property("http://plugin/preset", preset);
```

### 4. Enumerate and Control Parameters

```cpp
for (uint32_t i = 0; i < plugin.num_ports(); i++) {
    if (plugin.is_control_port(i) && plugin.is_input_port(i)) {
        const char* symbol = plugin.port_symbol(i);
        float value = plugin.get_control(i);
        std::cout << symbol << " = " << value << std::endl;
        
        // Modify parameter
        plugin.set_control(i, value * 0.5f);
    }
}
```

### 5. State Management

```cpp
// Save current state
plugin.save_state("/tmp/plugin_state");

// ... make changes ...

// Restore state
plugin.load_state("/tmp/plugin_state");
```

## Architecture

### Thread Safety

The library uses a dual-buffer system for control parameters:
- **Control Data**: Plugin-visible buffer, updated in real-time
- **Shadow Data**: Host-side buffer for thread-safe parameter access

This allows safe parameter automation without blocking audio processing.

### Feature Support

The library implements these LV2 extensions:
- **URID Map/Unmap**: URI-to-integer mapping for efficient runtime use
- **Options**: Communicate buffer size, sample rate, threading model
- **State**: Plugin state persistence in Turtle (TTL) format
- **Worker**: Background thread for non-realtime operations
- **Log**: Plugin logging infrastructure

### Port Discovery

On plugin load, ports are automatically categorized:
- Audio ports (input/output)
- Control ports (input/output)
- Atom ports (for events and properties)

## Real-World Use Cases

1. **Audio Effect Processor**: Load effects (reverb, delay, EQ) and process audio streams
2. **Instrument Host**: Host synthesizers and samplers with MIDI input via Atom ports
3. **Plugin Validator**: Test LV2 plugins for compliance and stability
4. **Preset Manager**: Save and restore plugin configurations
5. **Batch Processor**: Apply effects to audio files offline

## Limitations

- **MIDI/Atom Events**: Minimal support currently (extensible)
- **GUI**: No UI support (plugins are headless)
- **Presets**: Uses state interface, not preset extension
- **Worker Response**: Simplified compared to Ardour's implementation

## Extending the Library

To add MIDI support:

```cpp
// In LV2Plugin class, add atom sequence handling
void write_midi_event(uint32_t time, uint8_t* data, uint32_t size);

// Connect atom ports for MIDI input/output
void connect_atom_port(uint32_t port, LV2_Atom_Sequence* seq);
```

To add preset support:

```cpp
std::vector<std::string> get_presets();
bool load_preset(const char* uri);
```

## Troubleshooting

### Plugin fails to load
- Check plugin URI is correct
- Verify plugin is installed: `lv2ls | grep <name>`
- Check dependencies with `lv2info <plugin-uri>`

### No audio output
- Verify ports are connected: `plugin.connect_audio_port()`
- Check plugin is activated: `plugin.activate()`
- Ensure sample rate matches audio input

### Properties not working
- Plugin must support patch:Message extension
- Check property URI matches plugin's RDF definition
- Use `lv2info` to inspect supported properties

## Performance Notes

- Buffer size affects latency: smaller = lower latency, higher CPU
- Use power-of-two buffer sizes (128, 256, 512, 1024) for best performance
- Call `run()` from a real-time thread for pro audio applications
- Parameter changes are lock-free (dual-buffer system)

## Credits

Based on Ardour's LV2 implementation:
- Original code: Paul Davis, David Robillard, and Ardour contributors
- Simplified extraction: 2024
- License: LGPL v2.1 or later (compatible with Ardour)

## License

This library is released under the LGPL v2.1 or later, matching Ardour's licensing.

## Further Reading

- [LV2 Specification](https://lv2plug.in/)
- [Lilv Documentation](https://drobilla.net/software/lilv.html)
- [Ardour Source Code](https://github.com/Ardour/ardour)
- [LV2 Book](http://lv2plug.in/book/)
