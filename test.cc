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
    
    float in [513];
    float out[513];
    
    for (int i = 0 ; i < 513; i++) {
        in[i] = 0.1f ; //(i % 2 == 0) ? 0.5f : -0.5f; // Example input signal
        out[i] = 0.0f;
    }

    plugin.connect_audio_port(plugin.port_index("input"), in);
    plugin.connect_audio_port(plugin.port_index("output"), out);
    // plugin.run(512);

    // Example: Send atom path to control port (port 0)
    // This is typically used for loading files like IR files, model files, etc.
    printf("\n=== Example: Sending atom path ===\n");
    uint32_t control_port = plugin.port_index("control");
    if (control_port != UINT32_MAX && plugin.is_atom_port(control_port)) {
        printf("Sending file path to atom port %u (%s)\n", 
               control_port, plugin.port_symbol(control_port));
        
        // Example property URI (check plugin documentation for actual URI)
        const char* model_property = "http://github.com/mikeoliphant/neural-amp-modeler-lv2#model";
        const char* model_path = "/home/djshaji/Downloads/VOX AC30_4 1961 Fawn EF86/VX 304 NR Crunch BAL CAB.nam";
        
        plugin.send_atom_path(control_port, model_property, model_path);
        printf("Sent path: %s\n", model_path);
        printf("Property: %s\n", model_property);
        printf("\nNote: Run plugin.run() to process the message\n");
    }

    // plugin.run (512);
    
    // Example: Read atom output from notify port
    printf("\n=== Example: Reading atom output ===\n");
    uint32_t notify_port = plugin.port_index("notify");
    if (notify_port != UINT32_MAX && plugin.is_atom_port(notify_port)) {
        printf("Reading atom messages from port %u (%s)\n", 
               notify_port, plugin.port_symbol(notify_port));
        
        // Define callback to handle each atom event
        auto atom_callback = [](void* data, uint64_t frames, const LV2_Atom* atom) {
            LV2Plugin* p = (LV2Plugin*)data;
            const char* type_uri = p->get_atom_type_uri(atom->type);
            
            printf("  Event at frame %lu, size=%u, type=%u", 
                   frames, atom->size, atom->type);
            if (type_uri) {
                printf(" (%s)", type_uri);
            }
            printf("\n");
            
            // Try to parse as patch:Set message
            LV2Plugin::AtomProperty prop;
            if (p->read_patch_set(atom, prop)) {
                printf("    patch:Set property: %s\n", prop.property_uri.c_str());
                printf("    Value type URID: %u, size: %u\n", 
                       prop.value_type, prop.value_size);
                
                // Print value based on type
                const char* value_type_uri = p->get_atom_type_uri(prop.value_type);
                if (value_type_uri && strcmp(value_type_uri, LV2_ATOM__Float) == 0) {
                    float val = *(const float*)prop.value_data;
                    printf("    Float value: %f\n", val);
                } else if (value_type_uri && strcmp(value_type_uri, LV2_ATOM__Int) == 0) {
                    int32_t val = *(const int32_t*)prop.value_data;
                    printf("    Int value: %d\n", val);
                } else if (value_type_uri &&
                          (strcmp(value_type_uri, LV2_ATOM__String) == 0 ||
                           strcmp(value_type_uri, LV2_ATOM__Path) == 0)) {
                    printf("    String/Path value: %s\n", (const char*)prop.value_data);
                } else {
                    printf("    Value type: %s\n", value_type_uri ? value_type_uri : "(unknown)");
                }
            }
        };
        
        plugin.read_atom_sequence(notify_port, atom_callback, &plugin);
    }

    
    plugin.run(512);
    plugin.run(512);

    // Other atom message examples
    printf("\n=== Other atom message types ===\n");
    printf("plugin.send_atom_string(port, \"property:uri\", \"some text\");\n");
    printf("plugin.send_atom_uri(port, \"property:uri\", \"http://example.com\");\n");
    printf("plugin.send_atom_float(port, \"property:uri\", 1.5f);\n");
    printf("plugin.send_atom_int(port, \"property:uri\", 42);\n");

    
    printf ("\n=== Test output ===\n");
    for (int i = 0 ; i < 512; i++) {
        printf ("out[%d] = %f\n", i, out[i]);
    }

    return 0;
  }
