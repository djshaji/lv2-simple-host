# LV2 Plugin Host Application

An interactive LV2 plugin host built with the LV2 Simple Host Library. Load, inspect, and control LV2 audio plugins from the command line.

## Features

- **Plugin Discovery**: List all available LV2 plugins on your system
- **Plugin Loading**: Load any LV2 plugin by URI
- **Port Inspection**: View all plugin ports (audio, control, events)
- **Control Management**: Get/set control port values
- **Default Values**: Display and apply default control values
- **Interactive Command Interface**: User-friendly CLI for plugin exploration

## Building

```bash
# Build everything (library, example, host)
make all

# Build just the host
make host

# Run the host
make run-host
# or
LD_LIBRARY_PATH=. ./lv2_host
```

## Quick Start

### 1. List Available Plugins

```
> list
--- Available LV2 Plugins ---
Found 164 plugins:

 0. Calf Analyzer                      (http://calf.sourceforge.net/plugins/Analyzer)
 1. Calf Bass Enhancer                 (http://calf.sourceforge.net/plugins/BassEnhancer)
 ...
```

### 2. Load a Plugin

```
> load http://calf.sourceforge.net/plugins/Compressor
--- Loading Plugin ---
✓ Plugin loaded: Calf Compressor
  URI: http://calf.sourceforge.net/plugins/Compressor
  Ports: 22
✓ Plugin activated
```

### 3. Show Plugin Information

```
> info
=== Current State ===
Plugin: Calf Compressor
URI: http://calf.sourceforge.net/plugins/Compressor
Control inputs: 11
```

### 4. Inspect Ports

```
> ports
--- Port Information ---
  [0 ] in_l                 | Audio      | Input 
  [1 ] in_r                 | Audio      | Input 
  [2 ] out_l                | Audio      | Output
  [3 ] out_r                | Audio      | Output
  [4 ] bypass               | Control    | Input  | Value: 0.00
  [5 ] level_in             | Control    | Input  | Value: 1.00
  [10] threshold            | Control    | Input  | Value: 0.12
  [11] ratio                | Control    | Input  | Value: 2.00
  [12] attack               | Control    | Input  | Value: 20.00
  [13] release              | Control    | Input  | Value: 250.00
  [14] makeup               | Control    | Input  | Value: 1.00
  [15] knee                 | Control    | Input  | Value: 2.83
  [19] mix                  | Control    | Input  | Value: 1.00
  [20] events_in            | Event/Atom | Input 
  [21] events_out           | Event/Atom | Output

Summary:
  Audio: 2 input, 2 output
  Control: 11 input, 5 output
  Atom/Event: 1 input, 1 output
```

### 5. Show Default Control Values

```
> defaults
--- Setting Default Control Values ---
  bypass               = 0.0000
  level_in             = 1.0000
  threshold            = 0.1250
  ratio                = 2.0000
  attack               = 20.0000
  release              = 250.0000
  makeup               = 1.0000
  knee                 = 2.8284
  detection            = 0.0000
  stereo_link          = 0.0000
  mix                  = 1.0000
  Total: 11 control ports set to default
```

### 6. Modify Control Values

```
> set threshold 0.5
Modified 'threshold': 0.1250 → 0.5000

> set ratio 4.0
Modified 'ratio': 2.0000 → 4.0000

> set attack 10.0
Modified 'attack': 20.0000 → 10.0000
```

## Commands Reference

### `list`
List all available LV2 plugins on the system. Shows plugin name and URI for the first 20 plugins.

**Example:**
```
> list
--- Available LV2 Plugins ---
Found 164 plugins:
...
```

### `load <URI>`
Load and instantiate a plugin by its URI. Activates the plugin immediately.

**Example:**
```
> load http://calf.sourceforge.net/plugins/Compressor
```

**Common Calf Plugins:**
- `http://calf.sourceforge.net/plugins/Compressor`
- `http://calf.sourceforge.net/plugins/Filter`
- `http://calf.sourceforge.net/plugins/Flanger`
- `http://calf.sourceforge.net/plugins/Reverb`
- `http://calf.sourceforge.net/plugins/Gate`
- `http://calf.sourceforge.net/plugins/Limiter`
- `http://calf.sourceforge.net/plugins/Equalizer12Band`

### `info`
Display summary information about the currently loaded plugin.

**Output includes:**
- Plugin name
- Plugin URI
- Number of control inputs

### `ports`
Show detailed information about all plugin ports with their:
- Port index
- Port symbol/name
- Port type (Audio, Control, Event/Atom)
- Port direction (Input or Output)
- Current value (for control ports)

### `defaults`
Display all default control input values and apply them. This shows what values the plugin received when instantiated.

### `set <port_symbol> <value>`
Set a control port to a specific value. The command shows the old value and new value.

**Example:**
```
> set threshold 0.5
Modified 'threshold': 0.1250 → 0.5000
```

**Common Port Names:**
- `threshold` - Compression threshold
- `ratio` - Compression ratio
- `attack` - Attack time
- `release` - Release time
- `makeup` - Output makeup gain
- `bypass` - Bypass switch (0 = off/processing, 1 = bypass)
- `mix` - Dry/wet mix

### `ranges`
Show control port value ranges (current implementation shows current values; full min/max would require RDF parsing).

### `help`
Display all available commands.

### `quit` or `exit`
Exit the host application.

## Use Cases

### 1. Exploring Plugin Parameters

```bash
./lv2_host
> load http://calf.sourceforge.net/plugins/Compressor
> ports          # See all available parameters
> defaults       # Show defaults
```

### 2. Creating Plugin Chains Programmatically

Extend the host to load multiple plugins:
```cpp
PluginHost host1, host2;
host1.load_plugin("http://calf.sourceforge.net/plugins/Equalizer12Band");
host2.load_plugin("http://calf.sourceforge.net/plugins/Compressor");
```

### 3. Batch Parameter Setting

Use command piping:
```bash
cat << EOF | LD_LIBRARY_PATH=. ./lv2_host
load http://calf.sourceforge.net/plugins/Compressor
set threshold 0.5
set ratio 4.0
set attack 10.0
set release 100.0
help
quit
EOF
```

### 4. Plugin Discovery Script

Find specific plugin types:
```bash
LD_LIBRARY_PATH=. ./lv2_host << EOF
list
quit
EOF
```

## Architecture

### PluginHost Class

The `PluginHost` class manages a single LV2 plugin instance with these methods:

- `load_plugin(uri, sample_rate)` - Load and instantiate plugin
- `activate()` - Activate plugin for processing
- `show_ports()` - Display port information
- `set_default_controls()` - Display default values
- `modify_control(symbol, value)` - Set control value
- `show_control_ranges()` - Display control ranges
- `summary()` - Show plugin summary

### Main Loop

The interactive main loop:
1. Displays help
2. Reads user commands
3. Parses and executes commands
4. Displays results
5. Continues until user types `quit`

## Example Workflow

```bash
$ make run-host
╔════════════════════════════════════════════════════════╗
║         LV2 Plugin Host Application                   ║
║    Using LV2 Simple Host Library (Ardour-based)       ║
╚════════════════════════════════════════════════════════╝

> list
--- Available LV2 Plugins ---
Found 164 plugins:
...

> load http://calf.sourceforge.net/plugins/Compressor
--- Loading Plugin ---
✓ Plugin loaded: Calf Compressor
  URI: http://calf.sourceforge.net/plugins/Compressor
  Ports: 22
✓ Plugin activated

> defaults
--- Setting Default Control Values ---
  threshold            = 0.1250
  ratio                = 2.0000
  attack               = 20.0000
  release              = 250.0000
  makeup               = 1.0000
  Total: 11 control ports set to default

> set threshold 0.5
Modified 'threshold': 0.1250 → 0.5000

> set ratio 10.0
Modified 'ratio': 2.0000 → 10.0000

> quit
Goodbye!
```

## Extending the Host

### Add State Management

```cpp
// In PluginHost class
bool save_preset() {
    return _plugin->save_state("/tmp/my_preset");
}

bool load_preset() {
    return _plugin->load_state("/tmp/my_preset");
}
```

Then in main loop:
```cpp
else if (cmd[0] == "save-preset") {
    if (host.save_preset()) {
        std::cout << "Preset saved" << std::endl;
    }
}
else if (cmd[0] == "load-preset") {
    if (host.load_preset()) {
        std::cout << "Preset loaded" << std::endl;
    }
}
```

### Add Audio Processing

```cpp
// Connect audio buffers and process
float input[512], output[512];
plugin->connect_audio_port(0, input);
plugin->connect_audio_port(1, output);

// Fill input...
plugin->run(512);

// Use output...
```

### Add MIDI Support

Extend to handle MIDI events via Atom ports:
```cpp
void PluginHost::send_midi_note(uint8_t note, uint8_t velocity) {
    // Create MIDI note-on event
    // Write to atom input port
    // Call plugin->run()
}
```

## Testing

Run automated tests:
```bash
cat > test_commands.txt << 'EOF'
list
load http://calf.sourceforge.net/plugins/Compressor
info
ports
defaults
set threshold 0.5
set ratio 4.0
quit
EOF

LD_LIBRARY_PATH=. ./lv2_host < test_commands.txt
```

## Troubleshooting

### Plugin fails to load
1. Verify plugin URI is correct: `> list`
2. Check plugin is installed: `lv2ls | grep <name>`
3. Get plugin details: `lv2info <plugin-uri>`

### Control port not found
Make sure you spelled the port symbol correctly. Use `ports` to see exact names.

### Values not changing
- Verify port is an input control port (use `ports`)
- Make sure plugin is activated (auto-done by `load`)

## Performance Notes

- Plugin processing requires connecting audio buffers (not used in this CLI tool for demonstration)
- Control changes are lock-free (dual-buffer system)
- State save/load may be slow for large state files
- MIDI/Atom events require buffer management

## Further Development

Ideas for extending the host:

1. **Batch Processing**: Load audio files and process through plugin chain
2. **Preset Manager**: Save/load/organize plugin presets
3. **Visualization**: Display control port frequency responses
4. **MIDI Support**: Send MIDI note input to synth plugins
5. **Record Output**: Capture plugin audio output
6. **A/B Testing**: Compare different parameter sets
7. **Scripting**: Accept .lua or .js scripts for automation

## License

This host application is part of the LV2 Simple Host Library, released under LGPL v2.1 or later.

## Credits

Built using:
- **LV2 Specification**: David Robillard
- **Lilv Library**: David Robillard (RDF/LV2 host support)
- **Ardour Project**: Paul Davis, David Robillard (production LV2 implementation)
- **Calf Plugins**: Krzysztof Foltman (testing and examples)
