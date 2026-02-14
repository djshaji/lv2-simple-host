/*
 * LV2 Plugin Host - GTK4 User Interface
 * Provides a graphical interface for loading and controlling LV2 plugins
 */

#ifndef LV2_GTK4_HOST_H
#define LV2_GTK4_HOST_H

#include "json.hpp"
#include "lv2_simple_host.h"
#include <gtk/gtk.h>
#include <memory>
#include <vector>
#include <string>
#include <map>
#include <thread>
#include <atomic>
#include <mutex>
#include <functional>

#ifdef ENABLE_JACK
#include <jack/jack.h>
#endif

using json = nlohmann::json;

namespace LV2GTK4Host {

// ============================================================================
// Parameter Control Widget
// ============================================================================

/**
 * @brief Widget for controlling a single plugin parameter
 * 
 * Provides a slider or spinbutton for numeric control, with label and value display.
 * Thread-safe updates from the GTK UI thread.
 */
class ParameterControl {
public:
    /**
     * Create a parameter control
     * @param symbol Parameter symbol/name
     * @param min_val Minimum value
     * @param max_val Maximum value
     * @param default_val Default value
     * @param is_logarithmic Whether to use logarithmic scaling
     */
    ParameterControl(const char* symbol, float min_val, float max_val, 
                     float default_val, bool is_logarithmic = false);
    
    ~ParameterControl();
    
    // Get the parameter value
    float get_value() const;
    
    // Set the parameter value (from plugin)
    void set_value(float value, bool emit_signal = false);
    
    // Get GTK widget for packing into parent
    GtkWidget* get_widget() const;
    
    // Get parameter symbol
    const std::string& symbol() const { return _symbol; }
    
    // Signal: emitted when value changes from user input
    void set_value_changed_callback(std::function<void(float)> callback) {
        _value_changed_callback = callback;
    }
    
private:
    std::string _symbol;
    float _min_val, _max_val;
    bool _is_logarithmic;
    
    GtkBox* _box;           // Container
    GtkLabel* _label;       // Parameter name
    GtkScale* _scale;       // Slider
    GtkLabel* _value_label; // Current value display
    
    std::function<void(float)> _value_changed_callback;
    
    static void scale_value_changed(GtkScale* scale, gpointer user_data);
};

// ============================================================================
// File Control Widget
// ============================================================================

/**
 * @brief Widget for controlling a file/path property
 * 
 * Provides file chooser button for selecting files or directories.
 */
class FileControl {
public:
    FileControl(const char* symbol, const char* current_path = nullptr);
    ~FileControl();
    
    // Get the selected file path
    std::string get_path() const;
    
    // Set the path
    void set_path(const std::string& path);
    
    // Get GTK widget for packing into parent
    GtkWidget* get_widget() const;
    
    // Get property symbol
    const std::string& symbol() const { return _symbol; }
    
    // Signal: emitted when path changes from user input
    void set_path_changed_callback(std::function<void(const std::string&)> callback) {
        _path_changed_callback = callback;
    }
    
private:
    std::string _symbol;
    std::string _current_path;
    
    GtkBox* _box;           // Container
    GtkLabel* _label;       // Property name
    GtkButton* _button;     // File chooser button
    GtkLabel* _path_label;  // Current path display
    
    std::function<void(const std::string&)> _path_changed_callback;
    
    static void button_clicked(GtkButton* button, gpointer user_data);
};

// ============================================================================
// Toggle Control Widget
// ============================================================================

/**
 * @brief Widget for controlling a boolean property
 * 
 * Provides a checkbox for toggling boolean values.
 */
class ToggleControl {
public:
    ToggleControl(const char* symbol, bool default_state = false);
    ~ToggleControl();
    
    // Get the toggle state
    bool get_state() const;
    
    // Set the toggle state
    void set_state(bool state, bool emit_signal = false);
    
    // Get GTK widget for packing into parent
    GtkWidget* get_widget() const;
    
    // Get property symbol
    const std::string& symbol() const { return _symbol; }
    
    // Signal: emitted when state changes from user input
    void set_toggled_callback(std::function<void(bool)> callback) {
        _toggled_callback = callback;
    }
    
private:
    std::string _symbol;
    
    GtkBox* _box;           // Container
    GtkCheckButton* _check; // Checkbox widget
    
    std::function<void(bool)> _toggled_callback;
    
    static void toggled(GtkCheckButton* button, gpointer user_data);
};

// ============================================================================
// Port Information Widget
// ============================================================================

/**
 * @brief Displays information about a plugin port
 */
class PortInfoWidget {
public:
    PortInfoWidget(uint32_t index, const char* symbol, uint32_t type_flags,
                   const LV2SimpleHost::LV2Plugin* plugin);
    
    ~PortInfoWidget();
    
    GtkWidget* get_widget() const;
    
private:
    GtkBox* _box;
    uint32_t _index;
    std::string _symbol;
    uint32_t _type_flags;
};

// ============================================================================
// Plugin Info Panel
// ============================================================================

/**
 * @brief Displays general plugin information
 */
class PluginInfoPanel {
public:
    PluginInfoPanel();
    ~PluginInfoPanel();
    
    void set_plugin_info(const LV2SimpleHost::LV2Plugin* plugin);
    void clear();
    
    GtkWidget* get_widget() const;
    
private:
    GtkBox* _box;
    GtkLabel* _name_label;
    GtkLabel* _uri_label;
    GtkLabel* _ports_label;
    GtkLabel* _latency_label;
};

// ============================================================================
// JACK Client (Audio I/O)
// ============================================================================

#ifdef ENABLE_JACK
/**
 * @brief JACK audio client for connecting LV2 plugin to JACK
 * 
 * Manages JACK ports, audio buffers, and real-time processing.
 * Automatically connects to the first available audio ports.
 */
class JackClient {
public:
    JackClient();
    ~JackClient();
    
    // Initialize JACK client and connect
    bool init();
    
    // Connect ports for a loaded plugin
    bool connect_plugin(LV2SimpleHost::LV2Plugin* plugin);
    
    // Disconnect and cleanup
    void disconnect();
    
    // Check if connected
    bool is_connected() const { return _client != nullptr; }
    
    // Get client status
    const std::string& get_status() const { return _status; }
    
private:
    jack_client_t* _client;
    LV2SimpleHost::LV2Plugin* _plugin;
    std::vector<jack_port_t*> _input_ports;
    std::vector<jack_port_t*> _output_ports;
    std::string _status;
    
    // JACK process callback (static, bridges to instance method)
    static int process_callback(jack_nframes_t nframes, void* arg);
    int process(jack_nframes_t nframes);
    
    // Helper methods
    void auto_connect_ports();
    void cleanup_ports();
    void set_status(const std::string& msg);
};
#else
/**
 * @brief Stub JACK client when JACK support is disabled
 */
class JackClient {
public:
    JackClient() {}
    ~JackClient() {}
    bool init() { return false; }
    bool connect_plugin(LV2SimpleHost::LV2Plugin* plugin) { return false; }
    void disconnect() {}
    bool is_connected() const { return false; }
    const std::string& get_status() const { static std::string s("JACK disabled"); return s; }
};
#endif // ENABLE_JACK

// ============================================================================
// Plugin Host Window
// ============================================================================

/**
 * @brief Main GTK4 window for the LV2 plugin host
 * 
 * Manages plugin discovery, loading, control, and display.
 * Handles threading between GTK UI and audio processing.
 */
class PluginHostWindow {
public:
    PluginHostWindow();
    ~PluginHostWindow();
    
    // Initialize the GTK application and window
    bool init();
    
    // Show the window
    void show();
    
    // Hide the window
    void hide();
    
    // Main GTK window object
    GtkApplicationWindow* get_window() { return _window; }
    
    // Load a plugin by URI
    bool load_plugin(const char* uri);
    
    // Get currently loaded plugin
    LV2SimpleHost::LV2Plugin* get_plugin() { return _plugin.get(); }
    
private:
    static json plugins_json; // For storing plugin metadata loaded from JSON file
    // Main window and components
    GtkApplicationWindow* _window;
    GtkNotebook* _notebook;
    
    // Plugin info section
    PluginInfoPanel* _info_panel;
    
    // Plugin discovery section
    GtkBox* _discovery_box;
    GtkComboBoxText* _plugin_combo;
    GtkButton* _load_button;
    GtkButton* _refresh_button;
    
    // Controls section
    GtkBox* _controls_box;
    GtkScrolledWindow* _controls_scrolled;
    GtkBox* _controls_container;
    std::vector<std::unique_ptr<ParameterControl>> _parameters;
    std::vector<std::unique_ptr<FileControl>> _file_controls;
    std::vector<std::unique_ptr<ToggleControl>> _toggle_controls;
    
    // Ports section
    GtkBox* _ports_box;
    GtkScrolledWindow* _ports_scrolled;
    GtkBox* _ports_container;
    std::vector<std::unique_ptr<PortInfoWidget>> _port_displays;
    
    // State section
    GtkBox* _state_box;
    GtkEntry* _state_path_entry;
    GtkButton* _save_state_button;
    GtkButton* _load_state_button;
    
    // Loaded plugin
    std::unique_ptr<LV2SimpleHost::LV2Plugin> _plugin;
    LilvWorld* _world;
    
    // JACK audio client
    std::unique_ptr<JackClient> _jack_client;
    
    // Synchronization
    std::mutex _plugin_mutex;
    std::atomic<bool> _updating_parameters;
    
    // Callbacks
    static void on_load_clicked(GtkButton* button, gpointer user_data);
    static void on_refresh_clicked(GtkButton* button, gpointer user_data);
    static void on_save_state_clicked(GtkButton* button, gpointer user_data);
    static void on_load_state_clicked(GtkButton* button, gpointer user_data);
    
    // Helper methods
    void build_ui();
    void populate_plugin_list();
    void update_controls();
    void update_port_display();
    void clear_controls();
    void clear_ports();
    void show_error_dialog(const char* message);
    void show_info_dialog(const char* title, const char* message);
};

// ============================================================================
// GTK4 Application
// ============================================================================

/**
 * @brief Main GTK4 application wrapper
 */
class LV2HostApplication {
public:
    LV2HostApplication(int argc, char** argv);
    ~LV2HostApplication();
    
    // Run the application
    int run();
    
    PluginHostWindow* get_window() { return _window.get(); }
    
private:
    GtkApplication* _app;
    std::unique_ptr<PluginHostWindow> _window;
    int _argc;
    char** _argv;
    
    static void on_activate(GtkApplication* app, gpointer user_data);
};

} // namespace LV2GTK4Host

#endif // LV2_GTK4_HOST_H
