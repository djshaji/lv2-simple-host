#include <jack/jack.h>
#include <iostream>
#include <cstring>
#include <signal.h>
#include <atomic>
#include "lv2_simple_host.h"

// Global flag for shutdown
static std::atomic<bool> shutdown_requested(false);

// Signal handler
static void signal_handler(int sig) {
    shutdown_requested.store(true);
}

// Audio passthrough structure
struct AudioClient {
    jack_client_t* client;
    jack_port_t* input_port;
    jack_port_t* output_port;
    uint64_t sample_count;
    uint64_t xrun_count;
    LV2SimpleHost::LV2Plugin* plugin;
};

// Real-time audio process callback
static int process_callback(jack_nframes_t nframes, void* arg) {
    AudioClient* ac = static_cast<AudioClient*>(arg);
    
    // Get input and output buffers
    jack_default_audio_sample_t* in = static_cast<jack_default_audio_sample_t*>(
        jack_port_get_buffer(ac->input_port, nframes)
    );
    jack_default_audio_sample_t* out = static_cast<jack_default_audio_sample_t*>(
        jack_port_get_buffer(ac->output_port, nframes)
    );
    
    if (in && out) {
        // Real-time audio passthrough: copy input to output
        // std::memcpy(out, in, nframes * sizeof(jack_default_audio_sample_t));
        ac->plugin->connect_audio_port(ac->plugin->port_index("input"), in);
        ac->plugin->connect_audio_port(ac->plugin->port_index("output"), out);
        ac->plugin->run(nframes);
        ac->sample_count += nframes;
    }
    
    return 0;
}

// XRun (buffer underrun/overrun) callback
static int xrun_callback(void* arg) {
    AudioClient* ac = static_cast<AudioClient*>(arg);
    ac->xrun_count++;
    std::cerr << "XRun detected! Total xruns: " << ac->xrun_count << std::endl;
    return 0;
}

// Shutdown callback
static void shutdown_callback(void* arg) {
    std::cout << "\nJACK server shutdown detected" << std::endl;
    shutdown_requested.store(true);
}

int main() {
    // Create client structure
    AudioClient ac{};
    ac.client = nullptr;
    ac.input_port = nullptr;
    ac.output_port = nullptr;
    ac.sample_count = 0;
    ac.xrun_count = 0;

    // Open JACK client
    ac.client = jack_client_open("lv2-test-passthrough", JackNullOption, nullptr);
    if (!ac.client) {
        std::cerr << "Failed to open JACK client" << std::endl;
        std::cerr << "Make sure JACK server is running: jackd -d alsa" << std::endl;
        return 1;
    }

    std::cout << "JACK client opened successfully" << std::endl;
    
    // Get sample rate and buffer size
    jack_nframes_t sample_rate = jack_get_sample_rate(ac.client);
    jack_nframes_t buffer_size = jack_get_buffer_size(ac.client);
    
    std::cout << "Sample rate: " << sample_rate << " Hz" << std::endl;
    std::cout << "Buffer size: " << buffer_size << " frames" << std::endl;

    // Create input and output ports
    ac.input_port = jack_port_register(
        ac.client,
        "audio_in",
        JACK_DEFAULT_AUDIO_TYPE,
        JackPortIsInput,
        0
    );
    
    if (!ac.input_port) {
        std::cerr << "Failed to register input port" << std::endl;
        jack_client_close(ac.client);
        return 1;
    }

    ac.output_port = jack_port_register(
        ac.client,
        "audio_out",
        JACK_DEFAULT_AUDIO_TYPE,
        JackPortIsOutput,
        0
    );
    
    if (!ac.output_port) {
        std::cerr << "Failed to register output port" << std::endl;
        jack_port_unregister(ac.client, ac.input_port);
        jack_client_close(ac.client);
        return 1;
    }

    std::cout << "Audio ports registered" << std::endl;

    // Set callbacks
    jack_set_process_callback(ac.client, process_callback, &ac);
    jack_set_xrun_callback(ac.client, xrun_callback, &ac);
    jack_on_shutdown(ac.client, shutdown_callback, &ac);

    std::cout << "JACK client activated - real-time audio passthrough running" << std::endl;
    std::cout << "Connect audio sources to: lv2-test-passthrough:audio_in" << std::endl;
    std::cout << "Listen to output on: lv2-test-passthrough:audio_out" << std::endl;
    std::cout << "\nPress Ctrl+C to exit..." << std::endl;

    // Set signal handlers
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // Main loop with periodic stats
    uint64_t last_sample_count = 0;
    int stats_interval = 0;
    LV2SimpleHost::LV2Plugin* plugin = new LV2SimpleHost::LV2Plugin("http://github.com/mikeoliphant/neural-amp-modeler-lv2", sample_rate, buffer_size);
    
    if (!plugin->load()) {
        std::cerr << "Failed to load plugin: " << plugin->last_error() << std::endl;
        delete plugin;
        jack_deactivate(ac.client);
        jack_port_unregister(ac.client, ac.output_port);
        jack_port_unregister(ac.client, ac.input_port);
        jack_client_close(ac.client);
        return 1;
    } else {
        std::cout << "Plugin loaded successfully" << std::endl;
    }

    ac.plugin = plugin;
    for (int i = 0; i < plugin->num_ports(); ++i) {
        printf ("Port %u: %s\n", i, plugin->port_symbol(i));
    }
    

    plugin->activate();
    
    uint32_t control_port = plugin->port_index("control");
    if (control_port != UINT32_MAX && plugin->is_atom_port(control_port)) {
        printf("Sending file path to atom port %u (%s)\n", 
               control_port, plugin->port_symbol(control_port));
        
        // Example property URI (check plugin documentation for actual URI)
        const char* model_property = "http://github.com/mikeoliphant/neural-amp-modeler-lv2#model";
        const char* model_path = "/home/djshaji/Downloads/VOX AC30_4 1961 Fawn EF86/VX 304 NR Crunch BAL CAB.nam";
        
        plugin->send_atom_path(control_port, model_property, model_path);
        printf("Sent path: %s\n", model_path);
        printf("Property: %s\n", model_property);
        printf("\nNote: Run plugin.run() to process the message\n");
        plugin->run (0);
    }

    // plugin->run (512);
    
    // Example: Read atom output from notify port
    printf("\n=== Example: Reading atom output ===\n");
    uint32_t notify_port = plugin->port_index("notify");
    if (notify_port != UINT32_MAX && plugin->is_atom_port(notify_port)) {
        printf("Reading atom messages from port %u (%s)\n", 
               notify_port, plugin->port_symbol(notify_port));
        
        // Define callback to handle each atom event
        auto atom_callback = [](void* data, uint64_t frames, const LV2_Atom* atom) {
            LV2SimpleHost::LV2Plugin* p = (LV2SimpleHost::LV2Plugin*)data;
            const char* type_uri = p->get_atom_type_uri(atom->type);
            
            printf("  Event at frame %lu, size=%u, type=%u", 
                   frames, atom->size, atom->type);
            if (type_uri) {
                printf(" (%s)", type_uri);
            }
            printf("\n");
            
            // Try to parse as patch:Set message
            LV2SimpleHost::LV2Plugin::AtomProperty prop;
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
        
        plugin->read_atom_sequence(notify_port, atom_callback, plugin);
    }

    // Activate client
    if (jack_activate(ac.client)) {
        std::cerr << "Failed to activate JACK client" << std::endl;
        jack_port_unregister(ac.client, ac.output_port);
        jack_port_unregister(ac.client, ac.input_port);
        jack_client_close(ac.client);
        return 1;
    }

    while (!shutdown_requested.load()) {
        sleep(1);
        
        // Print statistics every 5 seconds
        if (++stats_interval >= 5) {
            stats_interval = 0;
            uint64_t current_samples = ac.sample_count;
            uint64_t samples_processed = current_samples - last_sample_count;
            double seconds = static_cast<double>(samples_processed) / sample_rate;
            
            std::cout << "Processed: " << (samples_processed / 1000) << "k samples ("
                      << seconds << "s), XRuns: " << ac.xrun_count << std::endl;
            
            last_sample_count = current_samples;
        }
    }

    // Cleanup
    std::cout << "\nShutting down..." << std::endl;
    plugin->deactivate();
    delete plugin;
    jack_deactivate(ac.client);
    jack_port_unregister(ac.client, ac.output_port);
    jack_port_unregister(ac.client, ac.input_port);
    jack_client_close(ac.client);

    std::cout << "Total samples processed: " << ac.sample_count << std::endl;
    std::cout << "Total XRuns: " << ac.xrun_count << std::endl;
    std::cout << "Done!" << std::endl;

    return 0;
}
