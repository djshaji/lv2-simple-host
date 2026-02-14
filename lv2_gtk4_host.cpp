/*
 * LV2 Plugin Host - GTK4 User Interface Implementation
 */

#include "lv2_gtk4_host.h"
#include <cstring>
#include <sstream>
#include <iostream>


namespace LV2GTK4Host {
json PluginHostWindow::plugins_json; // For storing plugin metadata loaded from JSON file
// ============================================================================
// ParameterControl Implementation
// ============================================================================

ParameterControl::ParameterControl(const char* symbol, float min_val, float max_val,
                                   float default_val, bool is_logarithmic)
    : _symbol(symbol)
    , _min_val(min_val)
    , _max_val(max_val)
    , _is_logarithmic(is_logarithmic)
{
    // Create container box
    _box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 6));
    gtk_widget_set_margin_start(GTK_WIDGET(_box), 12);
    gtk_widget_set_margin_end(GTK_WIDGET(_box), 12);
    gtk_widget_set_margin_top(GTK_WIDGET(_box), 6);
    gtk_widget_set_margin_bottom(GTK_WIDGET(_box), 6);
    
    // Create label
    _label = GTK_LABEL(gtk_label_new(symbol));
    gtk_label_set_xalign(GTK_LABEL(_label), 0.0f);
    gtk_label_set_markup(GTK_LABEL(_label), 
        (std::string("<b>") + symbol + "</b>").c_str());
    
    // Create horizontal box for slider and value
    GtkBox* hbox = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12));
    gtk_box_set_homogeneous(hbox, FALSE);
    
    // Create scale
    _scale = GTK_SCALE(gtk_scale_new_with_range(
        GTK_ORIENTATION_HORIZONTAL,
        min_val, max_val, (max_val - min_val) / 100.0f));
    
    gtk_scale_set_draw_value(_scale, FALSE);
    gtk_widget_set_hexpand(GTK_WIDGET(_scale), TRUE);
    gtk_scale_set_value_pos(_scale, GTK_POS_RIGHT);
    gtk_range_set_value(GTK_RANGE(_scale), default_val);
    
    // Create value label
    char val_text[32];
    snprintf(val_text, sizeof(val_text), "%.2f", default_val);
    _value_label = GTK_LABEL(gtk_label_new(val_text));
    gtk_label_set_width_chars(_value_label, 8);
    
    // Pack horizontally
    gtk_box_append(hbox, GTK_WIDGET(_scale));
    gtk_box_append(hbox, GTK_WIDGET(_value_label));
    
    // Pack vertically
    gtk_box_append(_box, GTK_WIDGET(_label));
    gtk_box_append(_box, GTK_WIDGET(hbox));
    
    // Connect signal
    g_signal_connect(_scale, "value-changed",
                    G_CALLBACK(ParameterControl::scale_value_changed),
                    this);
}

ParameterControl::~ParameterControl() {
    // GTK manages cleanup
}

float ParameterControl::get_value() const {
    return (float)gtk_range_get_value(GTK_RANGE(_scale));
}

void ParameterControl::set_value(float value, bool emit_signal) {
    g_signal_handlers_block_by_func(_scale,
        (gpointer)ParameterControl::scale_value_changed, this);
    
    gtk_range_set_value(GTK_RANGE(_scale), value);
    
    g_signal_handlers_unblock_by_func(_scale,
        (gpointer)ParameterControl::scale_value_changed, this);
    
    // Update label
    char val_text[32];
    snprintf(val_text, sizeof(val_text), "%.2f", value);
    gtk_label_set_text(_value_label, val_text);
}

GtkWidget* ParameterControl::get_widget() const {
    return GTK_WIDGET(_box);
}

void ParameterControl::scale_value_changed(GtkScale* scale, gpointer user_data) {
    ParameterControl* self = static_cast<ParameterControl*>(user_data);
    float value = (float)gtk_range_get_value(GTK_RANGE(scale));
    
    // Update label
    char val_text[32];
    snprintf(val_text, sizeof(val_text), "%.2f", value);
    gtk_label_set_text(self->_value_label, val_text);
    
    // Call callback if set
    if (self->_value_changed_callback) {
        self->_value_changed_callback(value);
    }
}

// ============================================================================
// PortInfoWidget Implementation
// ============================================================================

PortInfoWidget::PortInfoWidget(uint32_t index, const char* symbol,
                               uint32_t type_flags,
                               const LV2SimpleHost::LV2Plugin* plugin)
    : _index(index)
    , _symbol(symbol)
    , _type_flags(type_flags)
{
    _box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12));
    gtk_widget_set_margin_start(GTK_WIDGET(_box), 12);
    gtk_widget_set_margin_end(GTK_WIDGET(_box), 12);
    gtk_widget_set_margin_top(GTK_WIDGET(_box), 6);
    gtk_widget_set_margin_bottom(GTK_WIDGET(_box), 6);
    
    // Build type string
    std::string type_str;
    if (type_flags & 1) type_str += "Audio ";  // PORT_AUDIO
    if (type_flags & 2) type_str += "Control ";  // PORT_CONTROL
    if (type_flags & 4) type_str += "In ";     // PORT_INPUT
    if (type_flags & 8) type_str += "Out ";    // PORT_OUTPUT
    if (type_flags & 16) type_str += "Atom ";  // PORT_ATOM
    
    // Create labels
    GtkLabel* symbol_label = GTK_LABEL(gtk_label_new(symbol));
    gtk_label_set_xalign(symbol_label, 0.0f);
    gtk_widget_set_hexpand(GTK_WIDGET(symbol_label), TRUE);
    
    GtkLabel* type_label = GTK_LABEL(gtk_label_new(type_str.c_str()));
    gtk_label_set_xalign(type_label, 0.0f);
    
    GtkLabel* index_label = GTK_LABEL(gtk_label_new(std::to_string(index).c_str()));
    gtk_label_set_xalign(index_label, 1.0f);
    gtk_label_set_width_chars(index_label, 4);
    
    gtk_box_append(_box, GTK_WIDGET(index_label));
    gtk_box_append(_box, GTK_WIDGET(symbol_label));
    gtk_box_append(_box, GTK_WIDGET(type_label));
}

PortInfoWidget::~PortInfoWidget() {}

GtkWidget* PortInfoWidget::get_widget() const {
    return GTK_WIDGET(_box);
}

// ============================================================================
// PluginInfoPanel Implementation
// ============================================================================

PluginInfoPanel::PluginInfoPanel() {
    _box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 12));
    gtk_widget_set_margin_start(GTK_WIDGET(_box), 12);
    gtk_widget_set_margin_end(GTK_WIDGET(_box), 12);
    gtk_widget_set_margin_top(GTK_WIDGET(_box), 12);
    gtk_widget_set_margin_bottom(GTK_WIDGET(_box), 12);
    
    // Name
    GtkBox* name_hbox = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12));
    GtkLabel* name_title = GTK_LABEL(gtk_label_new("Name:"));
    gtk_label_set_markup(name_title, "<b>Name:</b>");
    _name_label = GTK_LABEL(gtk_label_new("—"));
    gtk_box_append(name_hbox, GTK_WIDGET(name_title));
    gtk_box_append(name_hbox, GTK_WIDGET(_name_label));
    
    // URI
    GtkBox* uri_hbox = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12));
    GtkLabel* uri_title = GTK_LABEL(gtk_label_new("URI:"));
    gtk_label_set_markup(uri_title, "<b>URI:</b>");
    _uri_label = GTK_LABEL(gtk_label_new("—"));
    gtk_label_set_wrap(_uri_label, TRUE);
    gtk_box_append(uri_hbox, GTK_WIDGET(uri_title));
    gtk_box_append(uri_hbox, GTK_WIDGET(_uri_label));
    
    // Ports
    GtkBox* ports_hbox = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12));
    GtkLabel* ports_title = GTK_LABEL(gtk_label_new("Ports:"));
    gtk_label_set_markup(ports_title, "<b>Ports:</b>");
    _ports_label = GTK_LABEL(gtk_label_new("—"));
    gtk_box_append(ports_hbox, GTK_WIDGET(ports_title));
    gtk_box_append(ports_hbox, GTK_WIDGET(_ports_label));
    
    // Latency
    GtkBox* lat_hbox = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12));
    GtkLabel* lat_title = GTK_LABEL(gtk_label_new("Latency:"));
    gtk_label_set_markup(lat_title, "<b>Latency:</b>");
    _latency_label = GTK_LABEL(gtk_label_new("—"));
    gtk_box_append(lat_hbox, GTK_WIDGET(lat_title));
    gtk_box_append(lat_hbox, GTK_WIDGET(_latency_label));
    
    gtk_box_append(_box, GTK_WIDGET(name_hbox));
    gtk_box_append(_box, GTK_WIDGET(uri_hbox));
    gtk_box_append(_box, GTK_WIDGET(ports_hbox));
    gtk_box_append(_box, GTK_WIDGET(lat_hbox));
}

PluginInfoPanel::~PluginInfoPanel() {}

void PluginInfoPanel::set_plugin_info(const LV2SimpleHost::LV2Plugin* plugin) {
    if (!plugin) {
        clear();
        return;
    }
    
    gtk_label_set_text(_name_label, plugin->name() ?: "Unknown");
    gtk_label_set_text(_uri_label, plugin->uri() ?: "");
    
    char buf[32];
    snprintf(buf, sizeof(buf), "%u", plugin->num_ports());
    gtk_label_set_text(_ports_label, buf);
    
    snprintf(buf, sizeof(buf), "%u samples", plugin->latency());
    gtk_label_set_text(_latency_label, buf);
}

void PluginInfoPanel::clear() {
    gtk_label_set_text(_name_label, "—");
    gtk_label_set_text(_uri_label, "—");
    gtk_label_set_text(_ports_label, "—");
    gtk_label_set_text(_latency_label, "—");
}

GtkWidget* PluginInfoPanel::get_widget() const {
    return GTK_WIDGET(_box);
}

// ============================================================================
// PluginHostWindow Implementation
// ============================================================================

PluginHostWindow::PluginHostWindow()
    : _window(nullptr)
    , _notebook(nullptr)
    , _info_panel(nullptr)
    , _world(nullptr)
    , _updating_parameters(false)
{
}

PluginHostWindow::~PluginHostWindow() {
    if (_world) {
        LV2SimpleHost::free_lv2_world(_world);
    }
}

bool PluginHostWindow::init() {
    // Initialize Lilv world
    _world = LV2SimpleHost::init_lv2_world();
    if (!_world) {
        std::cerr << "Failed to initialize LV2 world\n";
        return false;
    }
    
    // Create window
    GtkApplication * app = gtk_application_new("org.acoustixaudio.lv2host", G_APPLICATION_DEFAULT_FLAGS);
    _window = GTK_APPLICATION_WINDOW(gtk_application_window_new(app));
    gtk_window_set_title(GTK_WINDOW(_window), "LV2 Plugin Host");
    gtk_window_set_default_size(GTK_WINDOW(_window), 800, 600);
    
    build_ui();
    return true;
}

void PluginHostWindow::build_ui() {
    // Main content box
    GtkBox* main_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    gtk_widget_set_margin_top(GTK_WIDGET(main_box), 12);
    gtk_widget_set_margin_bottom(GTK_WIDGET(main_box), 12);
    
    // Header bar
    GtkHeaderBar* header = GTK_HEADER_BAR(gtk_header_bar_new());
    gtk_window_set_titlebar(GTK_WINDOW(_window), GTK_WIDGET(header));
    
    // Plugin discovery section
    _discovery_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12));
    gtk_widget_set_margin_start(GTK_WIDGET(_discovery_box), 12);
    gtk_widget_set_margin_end(GTK_WIDGET(_discovery_box), 12);
    gtk_widget_set_margin_top(GTK_WIDGET(_discovery_box), 12);
    gtk_widget_set_margin_bottom(GTK_WIDGET(_discovery_box), 12);
    
    GtkLabel* plugin_label = GTK_LABEL(gtk_label_new("Plugin:"));
    _plugin_combo = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    gtk_widget_set_hexpand(GTK_WIDGET(_plugin_combo), TRUE);
    
    _load_button = GTK_BUTTON(gtk_button_new_with_label("Load"));
    _refresh_button = GTK_BUTTON(gtk_button_new_with_label("Refresh"));
    
    gtk_box_append(_discovery_box, GTK_WIDGET(plugin_label));
    gtk_box_append(_discovery_box, GTK_WIDGET(_plugin_combo));
    gtk_box_append(_discovery_box, GTK_WIDGET(_load_button));
    gtk_box_append(_discovery_box, GTK_WIDGET(_refresh_button));
    
    // Connect signals
    g_signal_connect(_load_button, "clicked",
                    G_CALLBACK(PluginHostWindow::on_load_clicked), this);
    g_signal_connect(_refresh_button, "clicked",
                    G_CALLBACK(PluginHostWindow::on_refresh_clicked), this);
    
    // Notebook for tabs
    _notebook = GTK_NOTEBOOK(gtk_notebook_new());
    
    // *** Info Tab ***
    _info_panel = new PluginInfoPanel();
    gtk_notebook_append_page(_notebook, _info_panel->get_widget(),
                            gtk_label_new("Info"));
    
    // *** Controls Tab ***
    _controls_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    _controls_scrolled = GTK_SCROLLED_WINDOW(gtk_scrolled_window_new());
    gtk_scrolled_window_set_policy(_controls_scrolled,
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    
    _controls_container = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    gtk_scrolled_window_set_child(_controls_scrolled, GTK_WIDGET(_controls_container));

    gtk_widget_set_hexpand(GTK_WIDGET(_controls_scrolled), TRUE);
    gtk_widget_set_vexpand(GTK_WIDGET(_controls_scrolled), TRUE);

    gtk_box_append(_controls_box, GTK_WIDGET(_controls_scrolled));
    gtk_notebook_append_page(_notebook, GTK_WIDGET(_controls_box),
                            gtk_label_new("Controls"));
    
    // *** Ports Tab ***
    _ports_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    _ports_scrolled = GTK_SCROLLED_WINDOW(gtk_scrolled_window_new());
    gtk_scrolled_window_set_policy(_ports_scrolled,
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    
    _ports_container = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    gtk_scrolled_window_set_child(_ports_scrolled, GTK_WIDGET(_ports_container));
    gtk_widget_set_hexpand(GTK_WIDGET(_ports_scrolled), TRUE);
    gtk_widget_set_vexpand(GTK_WIDGET(_ports_scrolled), TRUE);
    gtk_box_append(_ports_box, GTK_WIDGET(_ports_scrolled));
    gtk_notebook_append_page(_notebook, GTK_WIDGET(_ports_box),
                            gtk_label_new("Ports"));
    
    // *** State Tab ***
    _state_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 12));
    gtk_widget_set_margin_start(GTK_WIDGET(_state_box), 12);
    gtk_widget_set_margin_end(GTK_WIDGET(_state_box), 12);
    gtk_widget_set_margin_top(GTK_WIDGET(_state_box), 12);
    gtk_widget_set_margin_bottom(GTK_WIDGET(_state_box), 12);
    
    GtkLabel* state_label = GTK_LABEL(gtk_label_new("State Directory:"));
    _state_path_entry = GTK_ENTRY(gtk_entry_new());
    gtk_entry_set_placeholder_text(_state_path_entry, "/path/to/state");
    
    GtkBox* button_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12));
    _save_state_button = GTK_BUTTON(gtk_button_new_with_label("Save State"));
    _load_state_button = GTK_BUTTON(gtk_button_new_with_label("Load State"));
    
    gtk_box_append(button_box, GTK_WIDGET(_save_state_button));
    gtk_box_append(button_box, GTK_WIDGET(_load_state_button));
    
    gtk_box_append(_state_box, GTK_WIDGET(state_label));
    gtk_box_append(_state_box, GTK_WIDGET(_state_path_entry));
    gtk_box_append(_state_box, GTK_WIDGET(button_box));
    
    gtk_notebook_append_page(_notebook, GTK_WIDGET(_state_box),
                            gtk_label_new("State"));
    
    g_signal_connect(_save_state_button, "clicked",
                    G_CALLBACK(PluginHostWindow::on_save_state_clicked), this);
    g_signal_connect(_load_state_button, "clicked",
                    G_CALLBACK(PluginHostWindow::on_load_state_clicked), this);
    
    // Pack everything
    gtk_box_append(main_box, GTK_WIDGET(_discovery_box));
    gtk_box_append(main_box, GTK_WIDGET(_notebook));
    
    gtk_window_set_child(GTK_WINDOW(_window), GTK_WIDGET(main_box));
    
    // Populate plugin list
    populate_plugin_list();
}

void PluginHostWindow::populate_plugin_list() {
    if (!_world) return;
    
    gtk_combo_box_text_remove_all(_plugin_combo);
    
    auto plugins = LV2SimpleHost::get_plugin_list(_world);
    for (const auto& uri : plugins) {
        std::string name = LV2SimpleHost::get_plugin_name(_world, uri.c_str());
        if (name.empty()) name = uri;
        std::string display = name;
        gtk_combo_box_text_append(_plugin_combo, uri.c_str(), display.c_str());

        plugins_json[name] = std::string(uri); // Store in JSON for potential future use
    }
    
    gtk_combo_box_set_active(GTK_COMBO_BOX(_plugin_combo), 0);
    std::cout << plugins_json.dump(2) << "\n";
    std::cout << "Discovered " << plugins_json.size() << " plugins\n";

}

void PluginHostWindow::clear_controls() {
    _parameters.clear();
    
    GtkWidget* child = gtk_widget_get_first_child(GTK_WIDGET(_controls_container));
    while (child) {
        GtkWidget* next = gtk_widget_get_next_sibling(child);
        gtk_box_remove(_controls_container, child);
        child = next;
    }
}

void PluginHostWindow::clear_ports() {
    _port_displays.clear();
    
    GtkWidget* child = gtk_widget_get_first_child(GTK_WIDGET(_ports_container));
    while (child) {
        GtkWidget* next = gtk_widget_get_next_sibling(child);
        gtk_box_remove(_ports_container, child);
        child = next;
    }
}

void PluginHostWindow::update_controls() {
    if (!_plugin) return;
    
    _updating_parameters = true;
    clear_controls();
    
    for (uint32_t i = 0; i < _plugin->num_ports(); i++) {
        if (_plugin->is_control_port(i) && _plugin->is_input_port(i)) {
            const char* symbol = _plugin->port_symbol(i);
            float value = _plugin->get_control(i);
            
            auto control = std::unique_ptr<ParameterControl>(
                new ParameterControl(symbol, 0.0f, 1.0f, value, false));
            
            control->set_value_changed_callback([this, i](float val) {
                if (!_updating_parameters) {
                    _plugin->set_control(i, val);
                }
            });
            
            gtk_box_append(_controls_container, control->get_widget());
            _parameters.push_back(std::move(control));
        }
    }
    
    _updating_parameters = false;
}

void PluginHostWindow::update_port_display() {
    if (!_plugin) return;
    
    clear_ports();
    
    for (uint32_t i = 0; i < _plugin->num_ports(); i++) {
        const char* symbol = _plugin->port_symbol(i);
        auto port_info = std::unique_ptr<PortInfoWidget>(
            new PortInfoWidget(i, symbol, 0, _plugin.get()));
        
        gtk_box_append(_ports_container, port_info->get_widget());
        _port_displays.push_back(std::move(port_info));
    }
}

void PluginHostWindow::show_error_dialog(const char* message) {
    GtkAlertDialog* dialog = gtk_alert_dialog_new("Error");
    gtk_alert_dialog_set_detail(dialog, message);
    gtk_alert_dialog_show(dialog, GTK_WINDOW(_window));
    g_object_unref(dialog);
}

void PluginHostWindow::show_info_dialog(const char* title, const char* message) {
    GtkAlertDialog* dialog = gtk_alert_dialog_new(title);
    gtk_alert_dialog_set_detail(dialog, message);
    gtk_alert_dialog_show(dialog, GTK_WINDOW(_window));
    g_object_unref(dialog);
}

bool PluginHostWindow::load_plugin(const char* uri) {
    std::lock_guard<std::mutex> lock(_plugin_mutex);
    
    // Create and load plugin
    auto new_plugin = std::unique_ptr<LV2SimpleHost::LV2Plugin>(
        new LV2SimpleHost::LV2Plugin(uri, 48000, 256));
    
    if (!new_plugin->load()) {
        show_error_dialog(new_plugin->last_error());
        return false;
    }
    
    new_plugin->activate();
    
    _plugin = std::move(new_plugin);
    
    // Update UI
    _info_panel->set_plugin_info(_plugin.get());
    update_controls();
    update_port_display();
    
    return true;
}

void PluginHostWindow::show() {
    gtk_window_present(GTK_WINDOW(_window));
}

void PluginHostWindow::hide() {
    gtk_window_close(GTK_WINDOW(_window));
}

// *** Callbacks ***

void PluginHostWindow::on_load_clicked(GtkButton* button, gpointer user_data) {
    PluginHostWindow* self = static_cast<PluginHostWindow*>(user_data);
    
    std::cout << plugins_json.dump(2) << "\n";
    gchar* name = gtk_combo_box_text_get_active_text(self->_plugin_combo);
    if (name) {
        std::string uri = plugins_json[name];
        std::cout << "Loading plugin: " << name << " (" << uri << ")\n";
        if (!self->load_plugin(uri.c_str())) {
            self->show_error_dialog("Failed to load plugin");
        }
        g_free(name);
    }
}

void PluginHostWindow::on_refresh_clicked(GtkButton* button, gpointer user_data) {
    PluginHostWindow* self = static_cast<PluginHostWindow*>(user_data);
    self->populate_plugin_list();
}

void PluginHostWindow::on_save_state_clicked(GtkButton* button, gpointer user_data) {
    PluginHostWindow* self = static_cast<PluginHostWindow*>(user_data);
    
    if (!self->_plugin) {
        self->show_error_dialog("No plugin loaded");
        return;
    }
    
    const char* path = gtk_editable_get_text(GTK_EDITABLE(self->_state_path_entry));
    if (!path || strlen(path) == 0) {
        self->show_error_dialog("Please specify a state directory");
        return;
    }
    
    if (self->_plugin->save_state(path)) {
        self->show_info_dialog("Success", "State saved successfully");
    } else {
        self->show_error_dialog("Failed to save state");
    }
}

void PluginHostWindow::on_load_state_clicked(GtkButton* button, gpointer user_data) {
    PluginHostWindow* self = static_cast<PluginHostWindow*>(user_data);
    
    if (!self->_plugin) {
        self->show_error_dialog("No plugin loaded");
        return;
    }
    
    const char* path = gtk_editable_get_text(GTK_EDITABLE(self->_state_path_entry));
    if (!path || strlen(path) == 0) {
        self->show_error_dialog("Please specify a state directory");
        return;
    }
    
    if (self->_plugin->load_state(path)) {
        self->show_info_dialog("Success", "State loaded successfully");
        self->update_controls();
    } else {
        self->show_error_dialog("Failed to load state");
    }
}

// ============================================================================
// LV2HostApplication Implementation
// ============================================================================

void LV2HostApplication::on_activate(GtkApplication* app, gpointer user_data) {
    LV2HostApplication* self = static_cast<LV2HostApplication*>(user_data);
    
    self->_window = std::unique_ptr<PluginHostWindow>(
        new PluginHostWindow());
    if (!self->_window->init()) {
        std::cerr << "Failed to initialize window\n";
        g_application_quit(G_APPLICATION(app));
        return;
    }
    
    gtk_window_set_application(GTK_WINDOW(self->_window->get_window()), app);
    self->_window->show();
}

LV2HostApplication::LV2HostApplication(int argc, char** argv)
    : _argc(argc)
    , _argv(argv)
{
    _app = gtk_application_new("com.example.lv2host", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(_app, "activate", G_CALLBACK(on_activate), this);
}

LV2HostApplication::~LV2HostApplication() {
    g_object_unref(_app);
}

int LV2HostApplication::run() {
    return g_application_run(G_APPLICATION(_app), _argc, _argv);
}

} // namespace LV2GTK4Host
