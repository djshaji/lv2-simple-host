#include "lv2_simple_host.h"
#include <iostream>
#include <vector>
#include <string>

using namespace LV2SimpleHost;

void print_port_types(LV2Plugin* plugin, uint32_t port_idx) {
    printf("    Port %u: %s - ", port_idx, plugin->port_symbol(port_idx));
    
    uint32_t flags = plugin->get_port_type_flags(port_idx);
    
    // Print type flags
    if (flags & LV2Plugin::PORT_AUDIO) printf("AUDIO ");
    if (flags & LV2Plugin::PORT_CONTROL) printf("CONTROL ");
    if (flags & LV2Plugin::PORT_ATOM) printf("ATOM ");
    if (flags & LV2Plugin::PORT_INPUT) printf("INPUT ");
    if (flags & LV2Plugin::PORT_OUTPUT) printf("OUTPUT ");
    
    // For atom ports, show buffer type
    if (plugin->is_atom_port(port_idx)) {
        const char* buffer_type = plugin->get_atom_buffer_type(port_idx);
        if (buffer_type) {
            printf("\n      Atom buffer type: %s", buffer_type);
        }
    }
    
    printf("\n");
}

int main () {
    // Initialize LV2 world
    LilvWorld* world = init_lv2_world();
    if (!world) {
        fprintf(stderr, "Failed to initialize LV2 world\n");
        return 1;
    }
    
    // List plugins
    auto plugins = get_plugin_list(world);
    printf("Available plugins:\n");
    for (const auto& uri : plugins) {
        printf("  %s\n", uri.c_str());
    }

    LV2Plugin plugin("http://github.com/mikeoliphant/neural-amp-modeler-lv2", 48000, 4096);
    if (!plugin.load()) {
        fprintf(stderr, "Failed to load plugin: %s\n", plugin.last_error());
        free_lv2_world(world);  
        return 1;
    }

    plugin.activate();
    printf("\nPlugin port information:\n");
    for (uint32_t i = 0 ; i < plugin.num_ports() ; i++) {
        print_port_types(&plugin, i);
    }
    
    // Example: Send atom path to control port (port 0)
    // This is typically used for loading files like IR files, model files, etc.
    printf("\n=== Example: Sending atom path ===\n");
    uint32_t control_port = plugin.port_index("control");
    if (control_port != UINT32_MAX && plugin.is_atom_port(control_port)) {
        printf("Sending file path to atom port %u (%s)\n", 
               control_port, plugin.port_symbol(control_port));
        
        // Example property URI (check plugin documentation for actual URI)
        const char* model_property = "http://github.com/mikeoliphant/neural-amp-modeler-lv2#model";
        const char* model_path = "/home/user/models/my_amp_model.nam";
        
        plugin.send_atom_path(control_port, model_property, model_path);
        printf("Sent path: %s\n", model_path);
        printf("Property: %s\n", model_property);
        printf("\nNote: Run plugin.run() to process the message\n");
    }
    
    // Other atom message examples
    printf("\n=== Other atom message types ===\n");
    printf("plugin.send_atom_string(port, \"property:uri\", \"some text\");\n");
    printf("plugin.send_atom_uri(port, \"property:uri\", \"http://example.com\");\n");
    printf("plugin.send_atom_float(port, \"property:uri\", 1.5f);\n");
    printf("plugin.send_atom_int(port, \"property:uri\", 42);\n");
    
    return 0;
  }
