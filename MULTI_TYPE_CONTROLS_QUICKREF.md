# Multi-Type Controls - Developer Quick Reference

## Quick Usage Guide

### 1. Float Controls (Already Working)

**Use Case**: Numeric parameters with sliders

```cpp
// In update_controls()
for (uint32_t i = 0; i < _plugin->num_ports(); ++i) {
    if (_plugin->is_control_port(i) && _plugin->is_input_port(i)) {
        auto control = std::make_unique<ParameterControl>(
            _plugin->port_symbol(i),     // "gain", "cutoff", etc.
            0.0f,                        // min value
            1.0f,                        // max value
            _plugin->get_control(i),     // current value
            false                        // logarithmic?
        );
        
        // Set callback when user changes value
        control->set_value_changed_callback([this, i](float val) {
            _plugin->set_control(i, val);
        });
        
        gtk_box_append(_controls_container, control->get_widget());
        _parameters.push_back(std::move(control));
    }
}
```

**UI Result**:
```
[Gain ━━━━●────────] 0.75
[Cutoff ──●───────] 0.45
```

### 2. File Controls (New - Ready to Use)

**Use Case**: File paths, sample loading, presets

```cpp
// Example: Sample file property
auto sample_control = std::make_unique<FileControl>(
    "sample_file",                  // property name
    "/path/to/default.wav"          // optional default path
);

// Set callback when user selects file
sample_control->set_path_changed_callback([this](const std::string& path) {
    std::cout << "User selected: " << path << "\n";
    
    // Set on plugin using property system
    using namespace LV2SimpleHost;
    Variant v(Variant::PATH, path);
    _plugin->set_property("http://example.com/sample_file", v);
});

gtk_box_append(_controls_container, sample_control->get_widget());
_file_controls.push_back(std::move(sample_control));
```

**UI Result**:
```
[Sample File]
[Browse...] /path/to/sample.wav
```

**Dialog Behavior**:
- Click "Browse..." button
- GTK4 file chooser opens
- User selects file
- Path updates automatically
- Callback fires with new path

### 3. Toggle Controls (New - Ready to Use)

**Use Case**: Boolean options, feature flags, on/off switches

```cpp
// Example: Normalization option
auto normalize_control = std::make_unique<ToggleControl>(
    "normalize_audio",              // property name
    false                           // default state (unchecked)
);

// Set callback when user toggles
normalize_control->set_toggled_callback([this](bool state) {
    std::cout << "Normalize: " << (state ? "ON" : "OFF") << "\n";
    
    // Set on plugin using property system
    using namespace LV2SimpleHost;
    _plugin->set_property("http://example.com/normalize", Variant(state));
});

gtk_box_append(_controls_container, normalize_control->get_widget());
_toggle_controls.push_back(std::move(normalize_control));
```

**UI Result**:
```
☑ Normalize Audio
☐ Apply Reverb
```

**Click Behavior**:
- Click checkbox to toggle
- Checkbox state updates visually
- Callback fires automatically
- Plugin property updated

## Common Patterns

### Pattern 1: Control Update from Plugin

```cpp
// If plugin value changes externally (e.g., from state load)
// Update the UI control

// Float control:
if (!_parameters.empty()) {
    _parameters[0]->set_value(new_value, false); // false = don't fire callback
}

// File control:
if (!_file_controls.empty()) {
    _file_controls[0]->set_path(new_path);
}

// Toggle control:
if (!_toggle_controls.empty()) {
    _toggle_controls[0]->set_state(true, false); // false = don't fire callback
}
```

### Pattern 2: Get Current Control Values

```cpp
// Get float value
float current_gain = _parameters[0]->get_value();

// Get file path
std::string current_path = _file_controls[0]->get_path();

// Get toggle state
bool is_enabled = _toggle_controls[0]->get_state();
```

### Pattern 3: Clear All Controls

```cpp
void PluginHostWindow::clear_controls() {
    _parameters.clear();
    _file_controls.clear();
    _toggle_controls.clear();
    
    // Clear all widgets from container
    GtkWidget* child = gtk_widget_get_first_child(GTK_WIDGET(_controls_container));
    while (child) {
        GtkWidget* next = gtk_widget_get_next_sibling(child);
        gtk_box_remove(_controls_container, child);
        child = next;
    }
}
```

## API Reference

### ParameterControl

```cpp
class ParameterControl {
public:
    // Constructor
    ParameterControl(const char* symbol, float min, float max, 
                     float default, bool logarithmic = false);
    
    // Accessors
    float get_value() const;
    void set_value(float value, bool emit_signal = false);
    const std::string& symbol() const;
    GtkWidget* get_widget() const;
    
    // Callbacks
    void set_value_changed_callback(std::function<void(float)> cb);
};
```

### FileControl

```cpp
class FileControl {
public:
    // Constructor
    FileControl(const char* symbol, const char* default_path = nullptr);
    
    // Accessors
    std::string get_path() const;
    void set_path(const std::string& path);
    const std::string& symbol() const;
    GtkWidget* get_widget() const;
    
    // Callbacks
    void set_path_changed_callback(std::function<void(const std::string&)> cb);
};
```

### ToggleControl

```cpp
class ToggleControl {
public:
    // Constructor
    ToggleControl(const char* symbol, bool default_state = false);
    
    // Accessors
    bool get_state() const;
    void set_state(bool state, bool emit_signal = false);
    const std::string& symbol() const;
    GtkWidget* get_widget() const;
    
    // Callbacks
    void set_toggled_callback(std::function<void(bool)> cb);
};
```

## Complete Example

```cpp
void PluginHostWindow::update_controls() {
    if (!_plugin) return;
    
    _updating_parameters = true;
    clear_controls();
    
    // Section: Audio Parameters
    GtkLabel* param_header = GTK_LABEL(gtk_label_new(""));
    gtk_label_set_markup(param_header, "<b>Audio Parameters</b>");
    gtk_box_append(_controls_container, GTK_WIDGET(param_header));
    
    // 1. Create float controls for control ports
    for (uint32_t i = 0; i < _plugin->num_ports(); ++i) {
        if (_plugin->is_control_port(i) && _plugin->is_input_port(i)) {
            auto control = std::make_unique<ParameterControl>(
                _plugin->port_symbol(i), 0.0f, 1.0f,
                _plugin->get_control(i), false
            );
            
            control->set_value_changed_callback([this, i](float val) {
                _plugin->set_control(i, val);
            });
            
            gtk_box_append(_controls_container, control->get_widget());
            _parameters.push_back(std::move(control));
        }
    }
    
    // Section: File Properties (if plugin supports them)
    if (/* plugin has file properties */) {
        GtkLabel* file_header = GTK_LABEL(gtk_label_new(""));
        gtk_label_set_markup(file_header, "<b>File Properties</b>");
        gtk_box_append(_controls_container, GTK_WIDGET(file_header));
        
        // 2. Create file controls for PATH properties
        auto sample_control = std::make_unique<FileControl>(
            "Sample File",
            ""  // no default
        );
        
        sample_control->set_path_changed_callback([this](const std::string& path) {
            using namespace LV2SimpleHost;
            Variant v(Variant::PATH, path);
            _plugin->set_property("http://example.com/sample", v);
        });
        
        gtk_box_append(_controls_container, sample_control->get_widget());
        _file_controls.push_back(std::move(sample_control));
    }
    
    // Section: Options (if plugin supports them)
    if (/* plugin has boolean properties */) {
        GtkLabel* option_header = GTK_LABEL(gtk_label_new(""));
        gtk_label_set_markup(option_header, "<b>Options</b>");
        gtk_box_append(_controls_container, GTK_WIDGET(option_header));
        
        // 3. Create toggle controls for BOOL properties
        auto normalize_control = std::make_unique<ToggleControl>(
            "Normalize Audio",
            false
        );
        
        normalize_control->set_toggled_callback([this](bool state) {
            using namespace LV2SimpleHost;
            _plugin->set_property("http://example.com/normalize", 
                                 Variant(state));
        });
        
        gtk_box_append(_controls_container, normalize_control->get_widget());
        _toggle_controls.push_back(std::move(normalize_control));
    }
    
    _updating_parameters = false;
}
```

## Thread Safety Notes

All controls are **GTK4 thread-safe**:

- ✅ Safe to create in GTK main thread
- ✅ Safe to update from GTK main thread
- ✅ Callbacks fire in GTK main thread
- ✅ Plugin modifications go through mutex
- ⚠️ Do NOT create/modify from audio thread

## Memory Considerations

Smart pointers handle lifecycle:

```cpp
// No manual cleanup needed
_parameters.clear();      // Deletes all ParameterControl objects
_file_controls.clear();   // Deletes all FileControl objects
_toggle_controls.clear(); // Deletes all ToggleControl objects
```

## Performance

- **No audio impact** - UI updates only
- **Fast creation** - Minimal overhead per control
- **Lightweight** - GTK4 native, simple widgets
- **Real-time safe** - Callbacks don't block

## Future Enhancements

### Planned

- [ ] Auto-discovery of plugin properties
- [ ] Enum/dropdown controls
- [ ] Color picker controls
- [ ] Range slider controls

### Under Consideration

- [ ] Control groups/sections
- [ ] Presets system
- [ ] MIDI learn for parameters
- [ ] Undo/redo
- [ ] Automation recording

## Troubleshooting

### FileControl dialog not appearing

```cpp
// Ensure dialog parent is correctly set:
gtk_file_dialog_open(dialog,
    GTK_WINDOW(gtk_widget_get_root(GTK_WIDGET(button))),  // Correct parent
    nullptr, callback, user_data);
```

### Callbacks not firing

```cpp
// Don't forget to set the callback:
control->set_value_changed_callback([this](float val) {
    // Handle value change
});

// For programmatic updates, pass false to avoid recursion:
control->set_value(new_val, false);  // Don't fire callback
```

### Memory leaks

```cpp
// Always use unique_ptr for controls:
std::vector<std::unique_ptr<FileControl>> _file_controls;  // Good

// Never use raw pointers:
std::vector<FileControl*> _file_controls;  // Bad - manual cleanup required

// Clear properly:
_file_controls.clear();  // Good - automatic deletion
```

## Testing Controls

```bash
# Build with all control types
make gtk4-host

# Run the host
LD_LIBRARY_PATH=. ./lv2_gtk4_host

# Load a plugin and observe:
# 1. Float controls work with sliders
# 2. (Future) File controls with file dialogs
# 3. (Future) Toggle controls with checkboxes
```

---

**Ready to extend with your own control types!** 🎛️
