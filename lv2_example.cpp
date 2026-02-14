/*
 * Example usage of LV2 Simple Host Library
 * 
 * Demonstrates:
 * - Loading a plugin
 * - Setting/getting control parameters
 * - Setting properties (PATH, STRING, URI types)
 * - Processing audio
 * - State save/load
 */

#include "lv2_simple_host.h"
#include <iostream>
#include <vector>
#include <cmath>

using namespace LV2SimpleHost;

void print_plugin_list() {
    std::cout << "=== Available LV2 Plugins ===" << std::endl;
    
    LilvWorld* world = init_lv2_world();
    if (!world) {
        std::cerr << "Failed to initialize Lilv world" << std::endl;
        return;
    }
    
    std::vector<std::string> plugins = get_plugin_list(world);
    for (size_t i = 0; i < plugins.size() && i < 10; i++) {
        std::string name = get_plugin_name(world, plugins[i].c_str());
        std::cout << i << ". " << name << std::endl;
        std::cout << "   URI: " << plugins[i] << std::endl;
    }
    
    std::cout << "... (" << plugins.size() << " total plugins)" << std::endl;
    
    free_lv2_world(world);
}

void example_basic_usage() {
    std::cout << "\n=== Basic Plugin Usage Example ===" << std::endl;
    
    // Create plugin instance
    // Replace with an actual plugin URI from your system
    const char* plugin_uri = "http://example.com/plugin";
    double sample_rate = 44100.0;
    uint32_t buffer_size = 512;
    
    LV2Plugin plugin(plugin_uri, sample_rate, buffer_size);
    
    // Load and activate
    if (!plugin.load()) {
        std::cerr << "Failed to load plugin: " << plugin.last_error() << std::endl;
        return;
    }
    
    std::cout << "Successfully loaded: " << plugin.name() << std::endl;
    std::cout << "URI: " << plugin.uri() << std::endl;
    std::cout << "Number of ports: " << plugin.num_ports() << std::endl;
    
    plugin.activate();
    
    // Enumerate ports
    std::cout << "\nPorts:" << std::endl;
    for (uint32_t i = 0; i < plugin.num_ports(); i++) {
        const char* symbol = plugin.port_symbol(i);
        std::string type;
        
        if (plugin.is_audio_port(i)) type += "Audio ";
        if (plugin.is_control_port(i)) type += "Control ";
        if (plugin.is_input_port(i)) type += "Input";
        if (plugin.is_output_port(i)) type += "Output";
        
        std::cout << "  " << i << ". " << symbol << " [" << type << "]";
        
        if (plugin.is_control_port(i)) {
            float value = plugin.get_control(i);
            std::cout << " = " << value;
        }
        std::cout << std::endl;
    }
    
    plugin.deactivate();
}

void example_control_parameters() {
    std::cout << "\n=== Control Parameters Example ===" << std::endl;
    
    const char* plugin_uri = "http://example.com/plugin";
    LV2Plugin plugin(plugin_uri, 44100.0, 512);
    
    if (!plugin.load()) {
        std::cerr << "Failed to load plugin" << std::endl;
        return;
    }
    
    plugin.activate();
    
    // Set control by port index
    uint32_t gain_port = plugin.port_index("gain");
    if (gain_port != UINT32_MAX) {
        std::cout << "Setting gain to 0.5" << std::endl;
        plugin.set_control(gain_port, 0.5f);
        
        // Get current value
        float current = plugin.get_control(gain_port);
        std::cout << "Current gain: " << current << std::endl;
    }
    
    // Iterate through all control inputs
    std::cout << "\nAll control inputs:" << std::endl;
    for (uint32_t i = 0; i < plugin.num_ports(); i++) {
        if (plugin.is_control_port(i) && plugin.is_input_port(i)) {
            std::cout << "  " << plugin.port_symbol(i) << " = ";
            std::cout << plugin.get_control(i) << std::endl;
        }
    }
    
    plugin.deactivate();
}

void example_properties() {
    std::cout << "\n=== Properties Example (PATH, STRING, URI) ===" << std::endl;
    
    const char* plugin_uri = "http://example.com/sampler";
    LV2Plugin plugin(plugin_uri, 44100.0, 512);
    
    if (!plugin.load()) {
        std::cerr << "Failed to load plugin" << std::endl;
        return;
    }
    
    // Set PATH property (e.g., sample file)
    const char* sample_file_property = "http://example.com/sample#file";
    Variant file_path(Variant::PATH, "/path/to/sample.wav");
    plugin.set_property(sample_file_property, file_path);
    
    std::cout << "Set sample file: " << file_path.get_path() << std::endl;
    
    // Set STRING property
    const char* name_property = "http://example.com/name";
    Variant name(Variant::STRING, "My Patch");
    plugin.set_property(name_property, name);
    
    std::cout << "Set name: " << name.get_string() << std::endl;
    
    // Set URI property
    const char* preset_property = "http://example.com/preset";
    Variant preset_uri(Variant::URI, "http://example.com/presets/default");
    plugin.set_property(preset_property, preset_uri);
    
    std::cout << "Set preset URI: " << preset_uri.get_uri() << std::endl;
    
    // Set numeric properties
    Variant volume(0.8f);
    plugin.set_property("http://example.com/volume", volume);
    
    Variant transpose(12);
    plugin.set_property("http://example.com/transpose", transpose);
    
    // Get property values
    if (plugin.has_property(sample_file_property)) {
        Variant current = plugin.get_property(sample_file_property);
        if (current.type() == Variant::PATH) {
            std::cout << "Current sample: " << current.get_path() << std::endl;
        }
    }
}

void example_audio_processing() {
    std::cout << "\n=== Audio Processing Example ===" << std::endl;
    
    const char* plugin_uri = "http://example.com/effect";
    double sample_rate = 44100.0;
    uint32_t buffer_size = 512;
    
    LV2Plugin plugin(plugin_uri, sample_rate, buffer_size);
    
    if (!plugin.load()) {
        std::cerr << "Failed to load plugin" << std::endl;
        return;
    }
    
    plugin.activate();
    
    // Allocate audio buffers
    std::vector<float> input_buffer(buffer_size);
    std::vector<float> output_buffer(buffer_size);
    
    // Generate test signal (sine wave)
    double freq = 440.0; // A4
    for (uint32_t i = 0; i < buffer_size; i++) {
        double t = i / sample_rate;
        input_buffer[i] = 0.5f * sin(2.0 * M_PI * freq * t);
    }
    
    // Find and connect audio ports
    uint32_t audio_in = UINT32_MAX;
    uint32_t audio_out = UINT32_MAX;
    
    for (uint32_t i = 0; i < plugin.num_ports(); i++) {
        if (plugin.is_audio_port(i)) {
            if (plugin.is_input_port(i) && audio_in == UINT32_MAX) {
                audio_in = i;
            } else if (plugin.is_output_port(i) && audio_out == UINT32_MAX) {
                audio_out = i;
            }
        }
    }
    
    if (audio_in != UINT32_MAX && audio_out != UINT32_MAX) {
        plugin.connect_audio_port(audio_in, input_buffer.data());
        plugin.connect_audio_port(audio_out, output_buffer.data());
        
        // Process audio
        plugin.run(buffer_size);
        
        // Check output
        float max_output = 0.0f;
        for (float sample : output_buffer) {
            max_output = std::max(max_output, std::abs(sample));
        }
        
        std::cout << "Processed " << buffer_size << " samples" << std::endl;
        std::cout << "Max output level: " << max_output << std::endl;
    } else {
        std::cout << "Could not find audio ports" << std::endl;
    }
    
    plugin.deactivate();
}

void example_state_management() {
    std::cout << "\n=== State Management Example ===" << std::endl;
    
    const char* plugin_uri = "http://example.com/synth";
    LV2Plugin plugin(plugin_uri, 44100.0, 512);
    
    if (!plugin.load()) {
        std::cerr << "Failed to load plugin" << std::endl;
        return;
    }
    
    plugin.activate();
    
    // Set some parameters
    uint32_t cutoff = plugin.port_index("cutoff");
    if (cutoff != UINT32_MAX) {
        plugin.set_control(cutoff, 1000.0f);
    }
    
    // Save state
    const char* state_dir = "/tmp/lv2_plugin_state";
    if (plugin.save_state(state_dir)) {
        std::cout << "State saved to: " << state_dir << std::endl;
    } else {
        std::cout << "State save not supported or failed" << std::endl;
    }
    
    // Modify parameters
    if (cutoff != UINT32_MAX) {
        plugin.set_control(cutoff, 500.0f);
        std::cout << "Cutoff changed to: " << plugin.get_control(cutoff) << std::endl;
    }
    
    // Restore state
    if (plugin.load_state(state_dir)) {
        std::cout << "State restored" << std::endl;
        if (cutoff != UINT32_MAX) {
            std::cout << "Cutoff restored to: " << plugin.get_control(cutoff) << std::endl;
        }
    }
    
    plugin.deactivate();
}

int main(int argc, char** argv) {
    (void)argc; (void)argv;
    std::cout << "LV2 Simple Host Library - Examples" << std::endl;
    std::cout << "===================================" << std::endl;
    
    // List available plugins
    print_plugin_list();
    
    // Run examples (these will fail without actual plugins)
    // Uncomment and modify URIs to match plugins on your system
    
    // example_basic_usage();
    // example_control_parameters();
    // example_properties();
    // example_audio_processing();
    // example_state_management();
    
    std::cout << "\n=== Demo Complete ===" << std::endl;
    std::cout << "Edit the example URIs to match plugins on your system" << std::endl;
    
    return 0;
}
