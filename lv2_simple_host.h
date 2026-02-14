/*
 * Simple LV2 Plugin Host Library
 * Based on Ardour's LV2 implementation
 * 
 * Provides basic LV2 plugin loading with essential features:
 * - URID Map/Unmap
 * - Options (buffer size, sample rate)
 * - State persistence
 * - Worker threads
 * - Property system (for complex types)
 */

#ifndef LV2_SIMPLE_HOST_H
#define LV2_SIMPLE_HOST_H

#include <string>
#include <map>
#include <vector>
#include <cstdint>
#include <memory>

#include <lilv/lilv.h>
#include <lv2/lv2plug.in/ns/lv2core/lv2.h>
#include <lv2/lv2plug.in/ns/ext/urid/urid.h>
#include <lv2/lv2plug.in/ns/ext/atom/atom.h>
#include <lv2/lv2plug.in/ns/ext/atom/forge.h>
#include <lv2/lv2plug.in/ns/ext/state/state.h>
#include <lv2/lv2plug.in/ns/ext/worker/worker.h>
#include <lv2/lv2plug.in/ns/ext/options/options.h>
#include <lv2/lv2plug.in/ns/ext/buf-size/buf-size.h>
#include <lv2/lv2plug.in/ns/ext/log/log.h>

namespace LV2SimpleHost {

// ============================================================================
// Variant - Type-safe value container
// ============================================================================

class Variant {
public:
    enum Type {
        NOTHING,  // Void
        BEATS,    // Temporal beats
        BOOL,     // Boolean
        DOUBLE,   // 64-bit float
        FLOAT,    // 32-bit float
        INT,      // Signed 32-bit
        LONG,     // Signed 64-bit
        PATH,     // File path string
        STRING,   // Raw string
        URI       // URI string
    };

    Variant() : _type(NOTHING), _long(0) {}
    explicit Variant(bool value) : _type(BOOL), _bool(value) {}
    explicit Variant(double value) : _type(DOUBLE), _double(value) {}
    explicit Variant(float value) : _type(FLOAT), _float(value) {}
    explicit Variant(int32_t value) : _type(INT), _int(value) {}
    explicit Variant(int64_t value) : _type(LONG), _long(value) {}
    
    Variant(Type type, const std::string& value) : _type(type), _string(value) {}
    
    Type type() const { return _type; }
    
    bool get_bool() const { return _bool; }
    double get_double() const { return _double; }
    float get_float() const { return _float; }
    int32_t get_int() const { return _int; }
    int64_t get_long() const { return _long; }
    const std::string& get_path() const { return _string; }
    const std::string& get_string() const { return _string; }
    const std::string& get_uri() const { return _string; }

private:
    Type _type;
    std::string _string;
    union {
        bool _bool;
        double _double;
        float _float;
        int32_t _int;
        int64_t _long;
    };
};

// ============================================================================
// URID Map - URI to integer mapping
// ============================================================================

class URIDMap {
public:
    URIDMap();
    ~URIDMap();
    
    LV2_URID map_uri(const char* uri);
    const char* unmap_uri(LV2_URID urid) const;
    
    LV2_Feature* urid_map_feature();
    LV2_Feature* urid_unmap_feature();
    
    // Common URIDs
    struct CommonURIDs {
        LV2_URID atom_Float;
        LV2_URID atom_Double;
        LV2_URID atom_Int;
        LV2_URID atom_Long;
        LV2_URID atom_Bool;
        LV2_URID atom_String;
        LV2_URID atom_Path;
        LV2_URID atom_URI;
        LV2_URID atom_URID;
        LV2_URID atom_Blank;
        LV2_URID atom_Object;
        LV2_URID atom_Sequence;
        LV2_URID atom_eventTransfer;
        LV2_URID patch_Set;
        LV2_URID patch_Get;
        LV2_URID patch_property;
        LV2_URID patch_value;
    };
    
    const CommonURIDs& urids() const { return _urids; }

private:
    std::map<std::string, LV2_URID> _uri_to_id;
    std::map<LV2_URID, std::string> _id_to_uri;
    LV2_URID _next_id;
    
    LV2_URID_Map _map;
    LV2_URID_Unmap _unmap;
    LV2_Feature _map_feature;
    LV2_Feature _unmap_feature;
    
    CommonURIDs _urids;
    
    static LV2_URID map_cb(LV2_URID_Map_Handle handle, const char* uri);
    static const char* unmap_cb(LV2_URID_Unmap_Handle handle, LV2_URID urid);
};

// ============================================================================
// Simple Worker - Background task execution
// ============================================================================

class SimpleWorker {
public:
    SimpleWorker();
    ~SimpleWorker();
    
    bool schedule(uint32_t size, const void* data);
    void emit_responses();
    
    // Called by plugin in work thread
    typedef LV2_Worker_Status (*WorkFunc)(void* instance, 
                                          LV2_Worker_Respond_Function respond,
                                          LV2_Worker_Respond_Handle handle,
                                          uint32_t size, const void* data);
    
    void set_work_func(WorkFunc func, void* instance);
    
private:
    struct WorkItem {
        std::vector<uint8_t> data;
    };
    
    std::vector<WorkItem> _requests;
    std::vector<WorkItem> _responses;
    WorkFunc _work_func;
    void* _instance;
};

// ============================================================================
// LV2 Plugin Host
// ============================================================================

class LV2Plugin {
public:
    // Port type flags (can be combined with bitwise OR)
    enum PortType {
        PORT_AUDIO = 1,
        PORT_CONTROL = 2,
        PORT_INPUT = 4,
        PORT_OUTPUT = 8,
        PORT_ATOM = 16
    };
    
    LV2Plugin(const char* plugin_uri, double sample_rate, uint32_t buffer_size);
    ~LV2Plugin();
    
    // Plugin lifecycle
    bool load();
    void activate();
    void deactivate();
    void run(uint32_t nframes);
    
    // Port management
    uint32_t num_ports() const;
    uint32_t port_index(const char* symbol) const;
    const char* port_symbol(uint32_t index) const;
    
    // Control ports (float values)
    float get_control(uint32_t port_index) const;
    void set_control(uint32_t port_index, float value);
    
    bool is_control_port(uint32_t port_index) const;
    bool is_input_port(uint32_t port_index) const;
    bool is_output_port(uint32_t port_index) const;
    bool is_audio_port(uint32_t port_index) const;
    bool is_atom_port(uint32_t port_index) const;
    
    // Get combined port type flags (e.g., PORT_CONTROL | PORT_INPUT)
    uint32_t get_port_type_flags(uint32_t port_index) const;
    
    // Get the atom buffer type URI for atom ports (e.g., atom:Sequence)
    // Returns nullptr if not an atom port or type unknown
    const char* get_atom_buffer_type(uint32_t port_index) const;
    
    // Audio port connection
    void connect_audio_port(uint32_t port_index, float* buffer);
    
    // Atom port management
    bool allocate_atom_buffers(uint32_t buffer_size = 4096);
    void send_atom_path(uint32_t port_index, const char* property_uri, const char* path);
    void send_atom_string(uint32_t port_index, const char* property_uri, const char* string);
    void send_atom_uri(uint32_t port_index, const char* property_uri, const char* uri);
    void send_atom_float(uint32_t port_index, const char* property_uri, float value);
    void send_atom_int(uint32_t port_index, const char* property_uri, int32_t value);
    
    // Reading atom output
    // Callback for processing each atom event in a sequence
    typedef void (*AtomEventCallback)(void* user_data, 
                                      uint64_t frames,
                                      const LV2_Atom* atom);
    
    void read_atom_sequence(uint32_t port_index, AtomEventCallback callback, void* user_data);
    
    // Helper to read patch:Set messages from atom output
    struct AtomProperty {
        std::string property_uri;
        LV2_URID value_type;
        const void* value_data;
        uint32_t value_size;
    };
    
    bool read_patch_set(const LV2_Atom* atom, AtomProperty& prop);
    
    // Get atom type URI for debugging/display
    const char* get_atom_type_uri(LV2_URID type) const;
    
    // Get raw atom buffer for advanced usage
    const uint8_t* get_atom_buffer(uint32_t port_index) const;
    uint32_t get_atom_buffer_size(uint32_t port_index) const;
    
    // Properties (complex types: PATH, STRING, URI, etc.)
    bool has_property(const char* property_uri) const;
    Variant get_property(const char* property_uri) const;
    void set_property(const char* property_uri, const Variant& value);
    
    // State management
    bool save_state(const char* directory);
    bool load_state(const char* directory);
    
    // Plugin info
    const char* uri() const;
    const char* name() const;
    uint32_t latency() const;
    
    // Error reporting
    const char* last_error() const { return _error.c_str(); }

private:
    // Lilv world and plugin
    LilvWorld* _world;
    const LilvPlugin* _plugin;
    LilvInstance* _instance;
    
    // Configuration
    std::string _plugin_uri;
    double _sample_rate;
    uint32_t _buffer_size;
    
    // Features
    URIDMap _urid_map;
    SimpleWorker* _worker;
    std::vector<LV2_Feature*> _features;
    LV2_Feature _map_feature;
    LV2_Feature _unmap_feature;
    LV2_Feature _options_feature;
    LV2_Feature _log_feature;
    LV2_Feature _worker_feature;
    
    LV2_Options_Option* _options;
    LV2_Worker_Schedule _worker_schedule;
    LV2_Log_Log _log;
    
    // Port data
    struct PortInfo {
        uint32_t index;
        std::string symbol;
        uint32_t type_flags;
        float* buffer;  // For control ports
        float default_value;
        std::string atom_buffer_type;  // URI of atom:bufferType, if applicable
        uint8_t* atom_buffer;  // For atom ports
        uint32_t atom_buffer_size;  // Size of atom buffer
    };
    
    std::vector<PortInfo> _ports;
    std::map<std::string, uint32_t> _port_indices;
    
    // Control data
    std::vector<float> _control_data;
    std::vector<float> _shadow_data;  // Pending changes
    
    // Properties
    std::map<std::string, Variant> _properties;
    
    // State interface
    const LV2_State_Interface* _state_iface;
    const LV2_Worker_Interface* _worker_iface;
    
    // Atom forge for property messages
    LV2_Atom_Forge _forge;
    
    // Error tracking
    std::string _error;
    
    // Helper methods
    bool init_features();
    bool discover_ports();
    void connect_control_ports();
    void connect_atom_ports();
    void clear_atom_buffers();
    bool forge_patch_set(uint8_t* buffer, uint32_t buffer_size,
                        const char* property_uri, LV2_URID value_type, 
                        uint32_t value_size, const void* value);
    
    void set_error(const char* msg);
    
    // Feature callbacks
    static LV2_Worker_Status work_schedule_cb(LV2_Worker_Schedule_Handle handle,
                                               uint32_t size, const void* data);
    static int log_printf_cb(LV2_Log_Handle handle, LV2_URID type,
                            const char* fmt, ...);
    static int log_vprintf_cb(LV2_Log_Handle handle, LV2_URID type,
                             const char* fmt, va_list args);
};

// ============================================================================
// Utility functions
// ============================================================================

// Initialize Lilv world and discover all plugins
LilvWorld* init_lv2_world();
void free_lv2_world(LilvWorld* world);

// List available plugins
std::vector<std::string> get_plugin_list(LilvWorld* world);

// Get plugin info without loading
std::string get_plugin_name(LilvWorld* world, const char* uri);

} // namespace LV2SimpleHost

#endif // LV2_SIMPLE_HOST_H
