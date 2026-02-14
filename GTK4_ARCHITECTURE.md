# LV2 GTK4 Host - Architecture & Developer Guide

## Overview

The LV2 GTK4 Host is a production-ready graphical interface for plugin hosting. It demonstrates:

- Modern C++ application architecture (C++11/14/17)
- GTK4 best practices for responsive UI
- Thread-safe parameter management
- Clean separation of concerns

## Architecture

### layered Design

```
Application Layer
    ↓
Event & Signal Handling
    ↓
UI Components (GTK4 Widgets)
    ↓
Plugin Host (LV2SimpleHost Library)
    ↓
Audio Plugin System (Lilv + LV2)
    ↓
System Plugins
```

### Class Hierarchy

```
LV2HostApplication (entry point)
    ├── LV2GTK4Host::LV2HostApplication
    │   └── manages GTK application lifecycle
    │
PluginHostWindow (main window)
    ├── manages all tabs and UI
    ├── uses: LV2Plugin (from library)
    ├── composes: PluginInfoPanel
    ├── composes: std::vector<ParameterControl>
    └── composes: std::vector<PortInfoWidget>

UI Components
    ├── ParameterControl
    │   ├── manages parameter slider
    │   ├── handles value changes
    │   └── displays current value
    │
    ├── PortInfoWidget
    │   └── displays port metadata
    │
    └── PluginInfoPanel
        └── displays plugin information
```

## Key Components

### 1. ParameterControl Widget

**Purpose:** Abstract a single parameter slider into a reusable UI component

**Responsibilities:**
- Create slider widget hierarchy
- Handle slider value changes
- Update value display
- Emit callbacks to parent

**Thread Safety:**
- GTK operations must happen on main thread
- Uses `g_signal_handlers_block_by_func` to prevent feedback loops
- Callbacks safe to call from any context

**Example Usage:**
```cpp
auto control = std::make_unique<ParameterControl>(
    "threshold",           // symbol
    -60.0f, 0.0f,         // min, max
    -24.0f,               // default
    true                  // is_logarithmic
);

control->set_value_changed_callback([](float value) {
    plugin->set_control(threshold_idx, value);
});

gtk_box_append(container, control->get_widget());
```

### 2. PortInfoWidget

**Purpose:** Display information about a single plugin port

**Displays:**
- Port index
- Port symbol
- Port type flags (Audio, Control, Input, Output, Atom)

**Design:**
- Read-only display (no interaction)
- Compact horizontal layout
- Color-coded or styled by type (extensible)

### 3. PluginInfoPanel

**Purpose:** Show plugin metadata in organized format

**Displays:**
- Plugin name
- Plugin URI
- Total port count
- Reported latency

**Features:**
- Updates when plugin loads
- Clears when plugin unloads
- Formatted display with labels

### 4. PluginHostWindow

**Purpose:** Main window orchestrating all UI and plugin operations

**Key Methods:**
```cpp
// Lifecycle
bool init();           // Initialize GTK and build UI
void show();          // Present window to user
void hide();          // Dismiss window

// Plugin management
bool load_plugin(const char* uri);
LV2Plugin* get_plugin();

// UI updates
void update_controls();        // Refresh parameter sliders
void update_port_display();    // Refresh port list
void clear_controls();         // Remove all sliders
void clear_ports();            // Remove port displays
```

**Member Variables:**
```cpp
// Notebook tabs
GtkNotebook* _notebook;

// Panel management
PluginInfoPanel* _info_panel;

// Plugin discovery
GtkComboBoxText* _plugin_combo;
GtkButton* _load_button;
GtkButton* _refresh_button;

// Parameter controls
GtkBox* _controls_container;
std::vector<std::unique_ptr<ParameterControl>> _parameters;

// Port display
GtkBox* _ports_container;
std::vector<std::unique_ptr<PortInfoWidget>> _port_displays;

// State management
GtkEntry* _state_path_entry;
GtkButton* _save_state_button;
GtkButton* _load_state_button;

// Plugin instance
std::unique_ptr<LV2SimpleHost::LV2Plugin> _plugin;
```

### 5. LV2HostApplication

**Purpose:** Wrap GTK application lifecycle

**Responsibilities:**
- Create GtkApplication
- Connect activate signal
- Initialize PluginHostWindow
- Run main loop

**Data Flow:**
```
main()
  ↓
LV2HostApplication(argc, argv)
  ├─ create GtkApplication
  ├─ connect on_activate callback
  ↓
LV2HostApplication::run()
  ├─ g_application_run()
  ├─ triggers on_activate when ready
  ├─ creates PluginHostWindow
  ↓
User Interaction
  ├─ Load plugin → load_plugin()
  ├─ Adjust slider → on_parameter_changed()
  ├─ Save state → on_save_state_clicked()
  ↓
g_application_quit()
  ↓
return exit code
```

## Signal & Callback System

### GTK Signals

The UI uses GTK's signal system for events:

```cpp
// Parameter changed
g_signal_connect(scale, "value-changed",
                G_CALLBACK(on_value_changed), user_data);

// Button pressed
g_signal_connect(button, "clicked",
                G_CALLBACK(on_load_clicked), this);
```

### Callback Pattern

Each callback has this structure:

```cpp
static void on_event_callback(GtkWidget* source, gpointer user_data) {
    // Cast user_data back to our object
    PluginHostWindow* self = static_cast<PluginHostWindow*>(user_data);
    
    // Read widget state
    gchar* text = gtk_combo_box_text_get_active_text(self->_combo);
    
    // Update our state
    self->do_something();
    
    // Clean up
    g_free(text);
}
```

## Parameter Update Flow

### User Adjusts Slider

```
User moves slider
    ↓
GTK emits "value-changed" signal
    ↓
scale_value_changed() callback
    ├─ Update value display label
    └─ Call _value_changed_callback (lambda)
        ↓
        lambda calls plugin->set_control(idx, value)
        ├─ Stores in _shadow_data
        └─ (copied to _control_data on next run())
```

### Plugin Updates Parameter

```
UI thread: user adjusts slider X times per second
    ↓
Callback is called X times per second
    ↓
set_control() is lock-free (atomic update)
    ↓
Audio thread: on run(), copies _shadow_data to _control_data
    ├─ Real-time safe
    └─ No locks or blocking
```

**Thread Safety:** ✓
- No locks needed
- Atomic shallow copy
- UI thread independent from audio thread

## UI Update Patterns

### Pattern 1: Disable Signals During Update

When updating from code (not user):

```cpp
// Block signals to prevent feedback
g_signal_handlers_block_by_func(scale,
    (gpointer)scale_value_changed, this);

// Update value
gtk_range_set_value(GTK_RANGE(scale), new_value);

// Re-enable signals
g_signal_handlers_unblock_by_func(scale,
    (gpointer)scale_value_changed, this);
```

### Pattern 2: Batch Updates

Loading a plugin with many parameters:

```cpp
_updating_parameters = true;  // Set flag

for (each control port) {
    create_control_widget();  // Build UI
}

_updating_parameters = false; // Signal complete
```

Use flag to skip callbacks during batch updates.

### Pattern 3: Lazy Widget Creation

Controls built on-demand when plugin loads:

```cpp
void update_controls() {
    clear_controls();  // Remove old widgets
    
    for (each port) {
        // Create new widget
        auto ctl = make_unique<ParameterControl>(...);
        
        // Add to container
        gtk_box_append(_controls_container, ctl->get_widget());
        
        // Track in vector
        _parameters.push_back(move(ctl));
    }
}
```

## Memory Management

### GTK Widget Lifecycle

GTK uses automatic memory management:

```cpp
// Creating widgets
GtkButton* btn = GTK_BUTTON(gtk_button_new_with_label("Click"));
// GTK allocates memory

// Adding to parent
gtk_box_append(parent_box, GTK_WIDGET(btn));
// Parent takes ownership

// Parent cleanup
gtk_window_destroy(GTK_WINDOW(_window));
// All children automatically destroyed
```

**Rule:** Don't manually `free()` GTK widgets.

### C++ Object Lifecycle

Smart pointers manage C++ objects:

```cpp
// Automatic allocation
std::unique_ptr<ParameterControl> control(
    new ParameterControl(...)
);

// Automatic deallocation when out of scope
control.~unique_ptr();  // Automatic

// In vectors
std::vector<std::unique_ptr<ParameterControl>> _parameters;
// Destructor called when vector destroyed
```

### Lilv World Lifecycle

Lilv world must be managed explicitly:

```cpp
_world = LV2SimpleHost::init_lv2_world();
// Create and load all plugins

// ... use plugins ...

LV2SimpleHost::free_lv2_world(_world);
// Clean up
```

## Error Handling

### User-Facing Errors

Use GTK dialogs:

```cpp
void show_error_dialog(const char* message) {
    GtkAlertDialog* dialog = gtk_alert_dialog_new();
    gtk_alert_dialog_set_message(dialog, "Error");
    gtk_alert_dialog_set_detail(dialog, message);
    gtk_alert_dialog_show(dialog, GTK_WINDOW(_window));
    g_object_unref(dialog);
}
```

### Plugin Load Errors

```cpp
bool load_plugin(const char* uri) {
    auto new_plugin = std::make_unique<LV2SimpleHost::LV2Plugin>(uri, 48000, 256);
    
    if (!new_plugin->load()) {
        show_error_dialog(new_plugin->last_error());  // Show user
        return false;
    }
    
    //... rest of loading ...
    return true;
}
```

### File I/O Errors

State save/load:

```cpp
if (plugin->save_state(path)) {
    show_info_dialog("Success", "State saved");
} else {
    show_error_dialog("Failed to save—check path");
}
```

## Extension Points

### Adding a New Tab

1. Create UI container:
   ```cpp
   GtkBox* _new_tab_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 12));
   ```

2. Add widgets to it

3. Append to notebook:
   ```cpp
   gtk_notebook_append_page(_notebook, GTK_WIDGET(_new_tab_box),
                           gtk_label_new("Tab Name"));
   ```

### Adding a New Component

1. Create new class in header:
   ```cpp
   class NewComponent {
   public:
       NewComponent();
       GtkWidget* get_widget() const;
   private:
       GtkBox* _box;
   };
   ```

2. Implement in cpp file

3. Use as member in PluginHostWindow:
   ```cpp
   std::unique_ptr<NewComponent> _component;
   ```

### Customizing Parameter Controls

Modify `ParameterControl` to:

- Add value range indicator
- Use logarithmic scaling
- Add preset buttons
- Add automation recording

## Building & Debugging

### Build with Debug Info

```bash
make debug gtk4-host
```

### Run Under Debugger

```bash
gdb -ex run --args ./lv2_gtk4_host
# Then in gdb: bt (backtrace)
```

### Enable GTK Debug Output

```bash
export GTK_DEBUG=all
./lv2_gtk4_host
```

### Profile Memory

```bash
valgrind --leak-check=full ./lv2_gtk4_host
```

## Performance Optimization

### Current Optimizations

1. **Lazy Widget Creation:** Controls created only when plugin loads
2. **Signal Blocking:** Prevents feedback during updates
3. **Lock-free Parameter Updates:** Atomic shallow copies
4. **Direct GTK Calls:** No abstraction overhead

### Potential Improvements

1. **Parameter Groups:** Group related controls
2. **Preset Widgets:** Quick preset buttons
3. **Visualization:** Frequency analyzer, waveform display
4. **MIDI Learn:** Map MIDI to parameters
5. **Undo/Redo:** Track parameter changes

## Testing

### Manual Tests

```bash
# Test plugin loading
make run-gtk4-host
# Try: Load different plugins, check Info tab

# Test parameter control
# Adjust sliders, verify values update

# Test state management
# Save state, reload plugin, load state

# Test error cases
# Try invalid path, try uninstalled plugin
```

### Automated Tests (Framework)

Create `test_gtk4_host.cpp`:
```cpp
#include "lv2_gtk4_host.h"

void test_plugin_loading() {
    PluginHostWindow window;
    assert(window.init());
    assert(window.load_plugin("http://calf/.../Compressor"));
    assert(window.get_plugin() != nullptr);
}
```

## Integration Examples

### Example 1: DAW Plugin

```cpp
// Create window
window = new GTK4PluginHost();
window->load_plugin("http://plugin/uri");

// Get current values for DAW automation
float threshold = window->get_plugin()->get_control(threshold_idx);

// DAW sends MIDI
window->get_plugin()->set_control(threshold_idx, new_value);
```

### Example 2: Batch Processing

```cpp
// Load plugin
window->load_plugin(uri);

// Process multiple files
for (const auto& file : files) {
    load_audio_file(file);
    window->get_plugin()->run(frames);
    save_output();
}
```

### Example 3: Preset Manager

```cpp
// List presets
for (const auto& preset : get_presets()) {
    window->get_plugin()->load_state(preset.path);
    // Use preset...
}
```

## Conclusion

The LV2 GTK4 Host demonstrates modern C++ desktop application development with:

- ✅ Clean architecture (separation of concerns)
- ✅ Responsive UI (GTK4 signals & callbacks)
- ✅ Thread safety (lock-free parameter updates)
- ✅ Error handling (user-friendly dialogs)
- ✅ Extensibility (easy to add features)

It serves as both a practical tool and a reference implementation for LV2 hosting.
