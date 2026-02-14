/*
 * LV2 Plugin Host Application
 * 
 * Demonstrates loading LV2 plugins and setting default control values
 * using the LV2 Simple Host Library
 */

#include "lv2_simple_host.h"
#include <iostream>
#include <iomanip>
#include <vector>
#include <sstream>

using namespace LV2SimpleHost;

// ============================================================================
// Plugin Host Class
// ============================================================================

class PluginHost {
public:
    PluginHost() : _plugin(nullptr) {}
    
    ~PluginHost() {
        if (_plugin) {
            _plugin->deactivate();
            delete _plugin;
        }
    }
    
    bool load_plugin(const char* plugin_uri, double sample_rate = 44100.0) {
        std::cout << "\n--- Loading Plugin ---" << std::endl;
        
        // Create plugin instance
        _plugin = new LV2Plugin(plugin_uri, sample_rate, 512);
        
        // Load the plugin
        if (!_plugin->load()) {
            std::cerr << "ERROR: Failed to load plugin" << std::endl;
            std::cerr << "Message: " << _plugin->last_error() << std::endl;
            delete _plugin;
            _plugin = nullptr;
            return false;
        }
        
        std::cout << "✓ Plugin loaded: " << _plugin->name() << std::endl;
        std::cout << "  URI: " << _plugin->uri() << std::endl;
        std::cout << "  Ports: " << _plugin->num_ports() << std::endl;
        
        return true;
    }
    
    bool activate() {
        if (!_plugin) {
            std::cerr << "ERROR: No plugin loaded" << std::endl;
            return false;
        }
        
        _plugin->activate();
        std::cout << "✓ Plugin activated" << std::endl;
        return true;
    }
    
    void show_ports() {
        if (!_plugin) return;
        
        std::cout << "\n--- Port Information ---" << std::endl;
        
        uint32_t audio_in = 0, audio_out = 0;
        uint32_t control_in = 0, control_out = 0;
        uint32_t atom_in = 0, atom_out = 0;
        
        for (uint32_t i = 0; i < _plugin->num_ports(); i++) {
            std::string type_str;
            std::string dir_str;
            
            if (_plugin->is_audio_port(i)) {
                type_str = "Audio";
                if (_plugin->is_input_port(i)) audio_in++;
                else audio_out++;
            } else if (_plugin->is_control_port(i)) {
                type_str = "Control";
                if (_plugin->is_input_port(i)) control_in++;
                else control_out++;
            } else {
                type_str = "Event/Atom";
                if (_plugin->is_input_port(i)) atom_in++;
                else atom_out++;
            }
            
            if (_plugin->is_input_port(i)) dir_str = "Input";
            else dir_str = "Output";
            
            std::cout << "  [" << std::setw(2) << i << "] " 
                      << std::left << std::setw(20) << _plugin->port_symbol(i)
                      << " | " << std::setw(10) << type_str
                      << " | " << std::setw(6) << dir_str;
            
            if (_plugin->is_control_port(i)) {
                float value = _plugin->get_control(i);
                std::cout << " | Value: " << std::fixed << std::setprecision(2) << value;
            }
            std::cout << std::endl;
        }
        
        std::cout << "\nSummary:" << std::endl;
        std::cout << "  Audio: " << audio_in << " input, " << audio_out << " output" << std::endl;
        std::cout << "  Control: " << control_in << " input, " << control_out << " output" << std::endl;
        std::cout << "  Atom/Event: " << atom_in << " input, " << atom_out << " output" << std::endl;
    }
    
    void set_default_controls() {
        if (!_plugin) {
            std::cerr << "ERROR: No plugin loaded" << std::endl;
            return;
        }
        
        std::cout << "\n--- Setting Default Control Values ---" << std::endl;
        
        int count = 0;
        for (uint32_t i = 0; i < _plugin->num_ports(); i++) {
            if (_plugin->is_control_port(i) && _plugin->is_input_port(i)) {
                float value = _plugin->get_control(i);
                
                std::cout << "  " << std::setw(20) << std::left << _plugin->port_symbol(i)
                          << " = " << std::fixed << std::setprecision(4) << value << std::endl;
                count++;
            }
        }
        
        if (count == 0) {
            std::cout << "  (No control ports)" << std::endl;
        } else {
            std::cout << "  Total: " << count << " control ports set to default" << std::endl;
        }
    }
    
    void modify_control(const char* port_symbol, float value) {
        if (!_plugin) {
            std::cerr << "ERROR: No plugin loaded" << std::endl;
            return;
        }
        
        uint32_t port = _plugin->port_index(port_symbol);
        if (port == UINT32_MAX) {
            std::cerr << "ERROR: Port '" << port_symbol << "' not found" << std::endl;
            return;
        }
        
        if (!_plugin->is_control_port(port)) {
            std::cerr << "ERROR: Port '" << port_symbol << "' is not a control port" << std::endl;
            return;
        }
        
        float old_value = _plugin->get_control(port);
        _plugin->set_control(port, value);
        float new_value = _plugin->get_control(port);
        
        std::cout << "Modified '" << port_symbol << "': " 
                  << std::fixed << std::setprecision(4) << old_value 
                  << " → " << new_value << std::endl;
    }
    
    void show_control_ranges() {
        if (!_plugin) {
            std::cerr << "ERROR: No plugin loaded" << std::endl;
            return;
        }
        
        std::cout << "\n--- Control Port Ranges ---" << std::endl;
        
        for (uint32_t i = 0; i < _plugin->num_ports(); i++) {
            if (_plugin->is_control_port(i) && _plugin->is_input_port(i)) {
                float current = _plugin->get_control(i);
                
                // TODO: Get min/max from plugin RDF
                // For now, show current value
                std::cout << "  " << std::setw(20) << std::left << _plugin->port_symbol(i);
                std::cout << " current: " << std::fixed << std::setprecision(4) << current << std::endl;
            }
        }
    }
    
    void summary() {
        if (!_plugin) {
            std::cout << "No plugin loaded" << std::endl;
            return;
        }
        
        std::cout << "\n=== Current State ===" << std::endl;
        std::cout << "Plugin: " << _plugin->name() << std::endl;
        std::cout << "URI: " << _plugin->uri() << std::endl;
        
        uint32_t control_count = 0;
        for (uint32_t i = 0; i < _plugin->num_ports(); i++) {
            if (_plugin->is_control_port(i) && _plugin->is_input_port(i)) {
                control_count++;
            }
        }
        std::cout << "Control inputs: " << control_count << std::endl;
    }
    
private:
    LV2Plugin* _plugin;
};

// ============================================================================
// Interactive Command Interface
// ============================================================================

void print_help() {
    std::cout << "\n=== LV2 Host Commands ===" << std::endl;
    std::cout << "  list              - List available plugins" << std::endl;
    std::cout << "  load <URI>        - Load a plugin by URI" << std::endl;
    std::cout << "  info              - Show plugin information" << std::endl;
    std::cout << "  ports             - Show detailed port information" << std::endl;
    std::cout << "  defaults          - Show and set default control values" << std::endl;
    std::cout << "  set <port> <val>  - Set control port to value" << std::endl;
    std::cout << "  ranges            - Show control value ranges" << std::endl;
    std::cout << "  help              - Show this help" << std::endl;
    std::cout << "  quit              - Exit" << std::endl;
}

void list_plugins() {
    std::cout << "\n--- Available LV2 Plugins ---" << std::endl;
    
    LilvWorld* world = init_lv2_world();
    if (!world) {
        std::cerr << "ERROR: Failed to initialize Lilv world" << std::endl;
        return;
    }
    
    std::vector<std::string> plugins = get_plugin_list(world);
    
    std::cout << "Found " << plugins.size() << " plugins:\n" << std::endl;
    
    for (size_t i = 0; i < plugins.size() && i < 20; i++) {
        std::string name = get_plugin_name(world, plugins[i].c_str());
        std::cout << std::setw(2) << i << ". " << std::left << std::setw(40) << name;
        std::cout << " (" << plugins[i] << ")" << std::endl;
    }
    
    if (plugins.size() > 20) {
        std::cout << "\n... and " << (plugins.size() - 20) << " more" << std::endl;
    }
    
    free_lv2_world(world);
}

std::vector<std::string> split_command(const std::string& line) {
    std::vector<std::string> parts;
    std::istringstream iss(line);
    std::string word;
    while (iss >> word) {
        parts.push_back(word);
    }
    return parts;
}

// ============================================================================
// Main Application
// ============================================================================

int main() {
    std::cout << "╔════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║         LV2 Plugin Host Application                   ║" << std::endl;
    std::cout << "║    Using LV2 Simple Host Library (Ardour-based)       ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════╝" << std::endl;
    
    PluginHost host;
    std::string line;
    bool running = true;
    
    print_help();
    
    while (running) {
        std::cout << "\n> ";
        std::getline(std::cin, line);
        
        if (line.empty()) continue;
        
        std::vector<std::string> cmd = split_command(line);
        
        if (cmd[0] == "quit" || cmd[0] == "exit") {
            std::cout << "Goodbye!" << std::endl;
            running = false;
        }
        else if (cmd[0] == "help") {
            print_help();
        }
        else if (cmd[0] == "list") {
            list_plugins();
        }
        else if (cmd[0] == "load") {
            if (cmd.size() < 2) {
                std::cerr << "Usage: load <URI>" << std::endl;
                continue;
            }
            host.load_plugin(cmd[1].c_str());
            host.activate();
        }
        else if (cmd[0] == "info") {
            host.summary();
        }
        else if (cmd[0] == "ports") {
            host.show_ports();
        }
        else if (cmd[0] == "defaults") {
            host.set_default_controls();
        }
        else if (cmd[0] == "set") {
            if (cmd.size() < 3) {
                std::cerr << "Usage: set <port_symbol> <value>" << std::endl;
                continue;
            }
            try {
                float value = std::stof(cmd[2]);
                host.modify_control(cmd[1].c_str(), value);
            } catch (const std::exception& e) {
                std::cerr << "ERROR: Invalid value: " << e.what() << std::endl;
            }
        }
        else if (cmd[0] == "ranges") {
            host.show_control_ranges();
        }
        else {
            std::cerr << "Unknown command: " << cmd[0] << std::endl;
            std::cout << "Type 'help' for available commands" << std::endl;
        }
    }
    
    return 0;
}
