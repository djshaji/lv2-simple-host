# LV2 Simple Host Library - API Documentation

## Table of Contents
1. [Overview](#overview)
2. [Architecture](#architecture)
3. [API Reference](#api-reference)
   - [Variant](#variant)
   - [URIDMap](#uridmap)
   - [SimpleWorker](#simpleworker)
   - [LV2Plugin](#lv2plugin)
   - [Utility Functions](#utility-functions)
4. [Common Usage Patterns](#common-usage-patterns)
5. [Error Handling](#error-handling)
6. [Thread Safety](#thread-safety)

---

## Overview

The **LV2 Simple Host Library** provides a C++ wrapper around the Lilv library for comprehensive LV2 plugin hosting. It abstracts away complex feature handling, port management, and state persistence, making it easy to:

- Discover and load LV2 plugins
- Query plugin metadata
- Manage control and audio ports
- Handle plugin state and properties
- Process audio in real-time

**Key Features:**
- Complete LV2 feature support (URID Map, Options, Log, Worker, State)
- Type-safe variant system
- Thread-safe parameter management  
- Real-time safe audio processing
- Based on Ardour's battle-tested implementation

**Namespace:** All classes exist in the `LV2SimpleHost` namespace.

---

## Architecture

### Class Hierarchy

```
LV2SimpleHost
├── Variant           (Type-safe value container)
├── URIDMap           (URI ↔ integer mapping)
├── SimpleWorker      (Background workload support)
└── LV2Plugin         (Main plugin host interface)
```

### Data Flow for Plugin Loading

```
User Code
   ↓
LV2Plugin::load()
   ├─ Initialize Lilv world (plugin discovery)
   ├─ Find plugin by URI
   ├─ Initialize features (URID, Options, Log, Worker)
   ├─ Instantiate plugin
   ├─ Discover ports
   └─ Connect control port buffers
   ↓
Plugin Ready for:
   ├─ activate()
   ├─ set_control() / get_control()
   └─ run() (audio processing)
```

---

## API Reference

### Variant

Type-safe value container for storing different data types. Used for properties and complex port values.

#### Type Enumeration

```cpp
enum Type {
    NOTHING,   // Void/empty value
    BEATS,     // Temporal beats (position)
    BOOL,      // Boolean (true/false)
    DOUBLE,    // 64-bit floating point
    FLOAT,     // 32-bit floating point
    INT,       // Signed 32-bit integer
    LONG,      // Signed 64-bit integer
    PATH,      // File path string
    STRING,    // Raw string data
    URI        // Uniform Resource Identifier
};
```

#### Constructors

```cpp
// Default constructor - creates empty variant
Variant();

// Type-specific constructors
explicit Variant(bool value);
explicit Variant(double value);
explicit Variant(float value);
explicit Variant(int32_t value);
explicit Variant(int64_t value);

// String-based constructors for complex types
Variant(Type type, const std::string& value);
// Example: Variant(Variant::PATH, "/path/to/file")
```

#### Methods

```cpp
// Get the type of this variant
Type type() const;

// Extract values (type-specific)
bool get_bool() const;
double get_double() const;
float get_float() const;
int32_t get_int() const;
int64_t get_long() const;
const std::string& get_path() const;
const std::string& get_string() const;
const std::string& get_uri() const;
```

#### Example Usage

```cpp
#include "lv2_simple_host.h"
using namespace LV2SimpleHost;

// Creating variants
Variant v1(45.5);           // FLOAT
Variant v2(100);            // INT
Variant v3(true);           // BOOL
Variant v4(Variant::PATH, "/home/audio/file.wav");

// Extracting values
if (v1.type() == Variant::FLOAT) {
    float val = v1.get_float();  // 45.5
}

// Type checking
if (v3.type() == Variant::BOOL && v3.get_bool()) {
    // Handle enabled state
}
```

---

### URIDMap

Manages URI-to-integer mapping, a core LV2 feature. Maps human-readable URIs to lightweight integers for real-time use.

#### The mapping system

The URIDMap maintains bidirectional mappings:
- Forward: URI string → LV2_URID (integer)
- Reverse: LV2_URID → URI string

Common URIs are pre-mapped for efficiency.

#### Constructors

```cpp
// Create new URID map with pre-mapped common URIs
URIDMap();
```

#### Methods

```cpp
// Map a URI to an integer ID (allocates new ID if first time)
LV2_URID map_uri(const char* uri);

// Get URI string from integer ID (nullptr if not found)
const char* unmap_uri(LV2_URID urid);

// Get LV2 feature for passing to plugin instantiation
LV2_Feature* urid_map_feature();
LV2_Feature* urid_unmap_feature();

// Access pre-mapped common URIs
const CommonURIDs& urids() const;
```

#### Pre-mapped Common URIDs

The `CommonURIDs` structure contains frequently-used URID mappings:

```cpp
CommonURIDs urids;
urids.atom_Float;         // Atom float type
urids.atom_Double;        // Atom double type
urids.atom_Int;           // Atom integer type
urids.atom_Long;          // Atom long integer type
urids.atom_Bool;          // Atom boolean type
urids.atom_String;        // Atom string type
urids.atom_Path;          // Atom file path type
urids.atom_URI;           // Atom URI type
urids.atom_Object;        // Atom object type
urids.atom_Sequence;      // Atom sequence type
urids.patch_Set;          // Patch Set message
urids.patch_Get;          // Patch Get message
urids.patch_property;     // Patch property URI
urids.patch_value;        // Patch value URI
```

#### Example Usage

```cpp
URIDMap map;

// Map custom URIs
LV2_URID my_uri = map.map_uri("http://example.com/my-plugin/param");
LV2_URID float_uri = map.map_uri(LV2_ATOM__Float);

// Unmapping
const char* uri_str = map.unmap_uri(my_uri);  // "http://example.com/..."

// Access pre-mapped common URIs
LV2_URID atom_int = map.urids().atom_Int;
LV2_URID patch_set = map.urids().patch_Set;

// Get features for plugin instantiation
std::vector<LV2_Feature*> features;
features.push_back(map.urid_map_feature());
features.push_back(map.urid_unmap_feature());
```

---

### SimpleWorker

Manages background work scheduling for plugins that need non-real-time operations like file I/O or heavy DSP.

#### Purpose

Plugins can schedule work to run in a background thread using the LV2 Worker extension. This allows:
- File I/O without real-time constraints
- Long-running computations
- Resource allocation
- Deferred operations

#### Constructors

```cpp
// Create new worker (typically managed internally)
SimpleWorker();
```

#### Methods

```cpp
// Schedule work to be done (called by plugin in real-time)
// Returns true if successfully scheduled
bool schedule(uint32_t size, const void* data);

// Process collected responses (call from non-RT thread)
void emit_responses();

// Set the work function and instance
void set_work_func(WorkFunc func, void* instance);
```

#### Work Function Type

```cpp
typedef LV2_Worker_Status (*WorkFunc)(
    void* instance,                          // Plugin instance
    LV2_Worker_Respond_Function respond,     // Callback to return results
    LV2_Worker_Respond_Handle handle,        // Opaque handle
    uint32_t size,                           // Data size
    const void* data                         // Work data
);
```

#### Return Values

```cpp
typedef enum {
    LV2_WORKER_SUCCESS = 0,        // Work completed successfully
    LV2_WORKER_ERR_UNKNOWN = 1     // Unknown error occurred
} LV2_Worker_Status;
```

#### Note

The `SimpleWorker` is typically managed internally by `LV2Plugin` and doesn't require direct usage in most applications.

---

### LV2Plugin

The main class for loading and managing an LV2 plugin instance. Provides the complete interface for plugin lifecycle, parameter management, and audio processing.

#### Constructors

```cpp
// Create plugin instance (doesn't load yet)
LV2Plugin(const char* plugin_uri,    // e.g., "http://calf.sourceforge.net/plugins/Compressor"
          double sample_rate,         // e.g., 44100.0 or 48000.0
          uint32_t buffer_size);      // e.g., 256, 512, etc.
```

#### Lifecycle Methods

```cpp
// Load plugin from disk and instantiate
// Returns true on success, false on error
// On error, use last_error() for details
bool load();

// Activate plugin (prepare for audio processing)
// Must call load() first
void activate();

// Deactivate plugin (stop audio processing)
void deactivate();

// Process audio/control for the given number of frames
// Copies pending control changes to plugin
// Should be called once per audio block
void run(uint32_t nframes);
```

#### Port Access Methods

```cpp
// Get total number of ports
uint32_t num_ports() const;

// Get numeric index by port symbol/name
// Returns UINT32_MAX if not found
uint32_t port_index(const char* symbol);

// Get port symbol by numeric index
// Returns nullptr if out of bounds
const char* port_symbol(uint32_t index) const;

// Port type queries
bool is_control_port(uint32_t port_index) const;  // Float parameter
bool is_input_port(uint32_t port_index) const;    // Input flow
bool is_output_port(uint32_t port_index) const;   // Output flow
bool is_audio_port(uint32_t port_index) const;    // Audio data
```

#### Control Port Management

```cpp
// Read current control value
// For input ports: returns the value the plugin will process next
// For output ports: returns the value the plugin last output
float get_control(uint32_t port_index) const;

// Set control value (queued for next run())
// Thread-safe: can be called from UI thread while audio processing
void set_control(uint32_t port_index, float value);
```

#### Audio Port Connection

```cpp
// Connect audio buffer to port
// Must be called before activate() for each audio port
// buffer must remain valid until deactivate()
void connect_audio_port(uint32_t port_index, float* buffer);
```

#### Property Management

```cpp
// Check if plugin supports a specific property
bool has_property(const char* property_uri) const;

// Get property value
Variant get_property(const char* property_uri) const;

// Set property value
void set_property(const char* property_uri, const Variant& value);
```

#### State Persistence

```cpp
// Save plugin state to directory
// Creates state.ttl file with all parameters and state
// Returns true on success
bool save_state(const char* directory);

// Load previously saved plugin state
// Restores all parameters and state from state.ttl
// Returns true on success
bool load_state(const char* directory);
```

#### Plugin Information

```cpp
// Get plugin URI
const char* uri() const;

// Get human-readable plugin name
const char* name() const;

// Get plugin latency in samples
// 0 if plugin doesn't report latency
uint32_t latency() const;

// Get last error message (if load() returned false)
const char* last_error() const;
```

#### Example: Complete Workflow

```cpp
using namespace LV2SimpleHost;

// Create plugin instance
LV2Plugin plugin("http://calf.sourceforge.net/plugins/Compressor", 48000, 256);

// Load plugin
if (!plugin.load()) {
    std::cerr << "Failed to load: " << plugin.last_error() << std::endl;
    return false;
}

// Activate for processing
plugin.activate();

// Find port indices
uint32_t threshold_idx = plugin.port_index("threshold");
uint32_t ratio_idx = plugin.port_index("ratio");

// Set parameters
plugin.set_control(threshold_idx, -20.0f);  // -20 dB
plugin.set_control(ratio_idx, 4.0f);        // 4:1 ratio

// Allocate audio buffers
float input_buffer[256];
float output_buffer[256];

// Connect audio ports
plugin.connect_audio_port(0, input_buffer);   // Port 0: audio in
plugin.connect_audio_port(2, output_buffer);  // Port 2: audio out

// Processing loop
for (int i = 0; i < num_blocks; i++) {
    // Fill input_buffer with audio data...
    
    // Process one block
    plugin.run(256);
    
    // Use output_buffer...
}

// Cleanup
plugin.deactivate();
```

---

### Utility Functions

#### World Management

```cpp
// Create and initialize Lilv world
// Discovers all plugins on the system
// Returns nullptr on failure
LilvWorld* init_lv2_world();

// Free Lilv world and all resources
void free_lv2_world(LilvWorld* world);
```

#### Plugin Discovery

```cpp
// Get list of all available plugin URIs
// Requires initialized Lilv world
std::vector<std::string> get_plugin_list(LilvWorld* world);

// Get human-readable name of a plugin
// Returns empty string if plugin not found
std::string get_plugin_name(LilvWorld* world, const char* uri);
```

#### Example: Discovering Plugins

```cpp
using namespace LV2SimpleHost;

// Initialize world
LilvWorld* world = init_lv2_world();

// Get all plugins
auto plugins = get_plugin_list(world);
std::cout << "Found " << plugins.size() << " plugins:\n";

for (const auto& uri : plugins) {
    std::string name = get_plugin_name(world, uri.c_str());
    std::cout << "  - " << name << "\n";
    std::cout << "    URI: " << uri << "\n";
}

// Cleanup
free_lv2_world(world);
```

---

## Common Usage Patterns

### Pattern 1: Simple Plugin Loading and Parameter Control

```cpp
#include "lv2_simple_host.h"
#include <iostream>

using namespace LV2SimpleHost;

int main() {
    // Create plugin instance
    LV2Plugin plugin("http://calf.sourceforge.net/plugins/Compressor", 44100, 256);
    
    // Load
    if (!plugin.load()) {
        std::cerr << "Error: " << plugin.last_error() << std::endl;
        return 1;
    }
    
    // Get plugin info
    std::cout << plugin.name() << " loaded\n";
    std::cout << "Ports: " << plugin.num_ports() << "\n";
    
    // Activate
    plugin.activate();
    
    // Set parameters by symbol
    uint32_t threshold = plugin.port_index("threshold");
    uint32_t ratio = plugin.port_index("ratio");
    
    plugin.set_control(threshold, -24.0f);
    plugin.set_control(ratio, 8.0f);
    
    // Your audio processing here...
    
    plugin.deactivate();
    return 0;
}
```

### Pattern 2: Port Enumeration

```cpp
void show_plugin_ports(LV2SimpleHost::LV2Plugin& plugin) {
    for (uint32_t i = 0; i < plugin.num_ports(); i++) {
        const char* symbol = plugin.port_symbol(i);
        
        std::cout << "[" << i << "] " << symbol << " | ";
        
        if (plugin.is_audio_port(i)) {
            std::cout << "Audio";
        } else if (plugin.is_control_port(i)) {
            std::cout << "Control (value: " 
                      << plugin.get_control(i) << ")";
        }
        
        if (plugin.is_input_port(i)) {
            std::cout << " | Input";
        }
        if (plugin.is_output_port(i)) {
            std::cout << " | Output";
        }
        
        std::cout << "\n";
    }
}
```

### Pattern 3: Parameter Presets

```cpp
struct Preset {
    std::string name;
    std::map<std::string, float> values;
};

void apply_preset(LV2SimpleHost::LV2Plugin& plugin, const Preset& preset) {
    for (const auto& [symbol, value] : preset.values) {
        uint32_t idx = plugin.port_index(symbol.c_str());
        if (idx != UINT32_MAX) {
            plugin.set_control(idx, value);
        }
    }
}

// Usage:
Preset vocal_comp{
    "Vocal Compressor",
    {
        {"threshold", -18.0f},
        {"ratio", 4.0f},
        {"attack", 10.0f},
        {"release", 200.0f},
        {"makeup", 1.0f}
    }
};

apply_preset(plugin, vocal_comp);
```

### Pattern 4: Real-Time Parameter Updates

```cpp
class AudioProcessor {
private:
    LV2SimpleHost::LV2Plugin plugin_;
    std::vector<float> input_buffer_;
    std::vector<float> output_buffer_;
    
public:
    AudioProcessor(const char* plugin_uri)
        : plugin_(plugin_uri, 48000, 256) {
        plugin_.load();
        plugin_.activate();
        
        input_buffer_.resize(256);
        output_buffer_.resize(256);
        
        // Connect audio ports
        plugin_.connect_audio_port(0, input_buffer_.data());
        plugin_.connect_audio_port(1, output_buffer_.data());
    }
    
    void process_audio(const float* input, float* output) {
        // Copy input
        std::copy(input, input + 256, input_buffer_.begin());
        
        // Process
        plugin_.run(256);
        
        // Copy output
        std::copy(output_buffer_.begin(), output_buffer_.end(), output);
    }
    
    // Can be called from UI thread - thread-safe
    void set_parameter(const char* symbol, float value) {
        uint32_t idx = plugin_.port_index(symbol);
        if (idx != UINT32_MAX) {
            plugin_.set_control(idx, value);
        }
    }
    
    ~AudioProcessor() {
        plugin_.deactivate();
    }
};
```

### Pattern 5: State Management

```cpp
// Save current preset
void save_preset(LV2SimpleHost::LV2Plugin& plugin, const std::string& path) {
    if (!plugin.save_state(path.c_str())) {
        std::cerr << "Failed to save state\n";
    } else {
        std::cout << "Preset saved to " << path << "\n";
    }
}

// Restore preset
void load_preset(LV2SimpleHost::LV2Plugin& plugin, const std::string& path) {
    if (!plugin.load_state(path.c_str())) {
        std::cerr << "Failed to load state\n";
    } else {
        std::cout << "Preset loaded from " << path << "\n";
    }
}
```

---

## Error Handling

### Error Reporting

All errors are reported through `last_error()`:

```cpp
LV2Plugin plugin(uri, sample_rate, buffer_size);

if (!plugin.load()) {
    // Get detailed error message
    const char* error = plugin.last_error();
    std::cerr << "Plugin load failed: " << error << std::endl;
    
    return false;
}
```

### Common Error Cases

| Error | Cause | Solution |
|-------|-------|----------|
| "Invalid plugin URI" | Malformed URI format | Verify URI format |
| "Plugin not found" | URI doesn't exist on system | Use `get_plugin_list()` to find valid URIs |
| "Failed to instantiate plugin" | Plugin dependencies missing | Install required LV2 extensions |
| "Failed to create Lilv world" | System initialization failed | Check Lilv library installation |

### Defensive Programming

```cpp
bool safe_plugin_operation(const char* plugin_uri) {
    LV2Plugin plugin(plugin_uri, 44100, 256);
    
    // Check loading
    if (!plugin.load()) {
        std::cerr << "Load failed: " << plugin.last_error() << std::endl;
        return false;
    }
    
    // Check port existence
    uint32_t idx = plugin.port_index("some_control");
    if (idx == UINT32_MAX) {
        std::cerr << "Port not found\n";
        return false;
    }
    
    // Safe parameter set
    plugin.activate();
    plugin.set_control(idx, 0.5f);
    plugin.run(256);
    plugin.deactivate();
    
    return true;
}
```

---

## Thread Safety

### Thread-Safe Operations

✅ **Safe to call from different threads:**
- `set_control()` - Set parameter values from UI thread
- `get_control()` - Read control values
- `has_property()`, `get_property()` - Query properties

### NOT Thread-Safe

❌ **Must call from same thread:**
- `load()` - Plugin instantiation
- `activate()` / `deactivate()` - Lifecycle management
- `run()` - Audio processing
- `connect_audio_port()` - Port connections
- `save_state()` / `load_state()` - State operations

### Safe Pattern: UI + Audio Threads

```cpp
class ThreadSafeHost {
private:
    LV2SimpleHost::LV2Plugin plugin_;
    std::thread audio_thread_;
    std::atomic<bool> running_{false};
    
public:
    ThreadSafeHost(const char* uri) : plugin_(uri, 48000, 256) {}
    
    // Called from main thread
    void initialize() {
        plugin_.load();
        plugin_.activate();
        running_ = true;
        audio_thread_ = std::thread(&ThreadSafeHost::audio_loop, this);
    }
    
    // Called from UI thread - THREAD SAFE
    void set_parameter(const char* symbol, float value) {
        uint32_t idx = plugin_.port_index(symbol);
        if (idx != UINT32_MAX) {
            plugin_.set_control(idx, value);  // Safe!
        }
    }
    
    // Called from audio thread
    void audio_loop() {
        float in_buffer[256], out_buffer[256];
        
        while (running_) {
            // Get audio...
            plugin_.run(256);
            // Send audio...
            
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    
    // Cleanup
    ~ThreadSafeHost() {
        running_ = false;
        if (audio_thread_.joinable()) {
            audio_thread_.join();
        }
        plugin_.deactivate();
    }
};
```

---

## Building and Linking

### Include Header

```cpp
#include "lv2_simple_host.h"
```

### Link Library

#### Dynamic Linking
```bash
g++ -std=c++11 myapp.cpp -o myapp -L. -llv2_simple_host -llilv-0
```

#### Static Linking
```bash
g++ -std=c++11 myapp.cpp -o myapp liblv2_simple_host.a -lilv-0
```

### Runtime Dependencies

```bash
# On Linux, may need to set library path
export LD_LIBRARY_PATH=.:$LD_LIBRARY_PATH
./myapp
```

---

## API Summary Table

| Class | Purpose | Key Methods |
|-------|---------|-------------|
| **Variant** | Type-safe value container | `type()`, `get_*()`|
| **URIDMap** | URI ↔ integer mapping | `map_uri()`, `unmap_uri()`, `urids()` |
| **SimpleWorker** | Background work queue | `schedule()`, `emit_responses()` |
| **LV2Plugin** | Plugin host interface | `load()`, `activate()`, `run()`, `set_control()`, `get_control()` |

---

## Version Information

- **Based on:** Ardour's LV2 implementation
- **LV2 Specification:** 1.0+
- **C++ Standard:** C++11 or later
- **Dependencies:** liblilv-0, lv2 development headers

---

## Additional Resources

- [LV2 Specification](https://lv2plug.in/)
- [Lilv Documentation](https://drobilla.net/software/lilv/)
- [Ardour Audio Workstation](https://ardour.org/)
- Example implementations in [lv2_host.cpp](lv2_host.cpp) and [lv2_example.cpp](lv2_example.cpp)
