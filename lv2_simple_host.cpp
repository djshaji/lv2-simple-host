/*
 * Simple LV2 Plugin Host Library - Implementation
 * Based on Ardour's LV2 implementation
 */

#include "lv2_simple_host.h"
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <algorithm>

#include <lv2/lv2plug.in/ns/ext/patch/patch.h>
#include <lv2/lv2plug.in/ns/ext/parameters/parameters.h>
#include <lv2/lv2plug.in/ns/ext/atom/util.h>

namespace LV2SimpleHost {

// ============================================================================
// URIDMap Implementation
// ============================================================================

URIDMap::URIDMap() : _next_id(1) {
    _map.handle = this;
    _map.map = map_cb;
    _unmap.handle = this;
    _unmap.unmap = unmap_cb;
    
    _map_feature.URI = LV2_URID__map;
    _map_feature.data = &_map;
    _unmap_feature.URI = LV2_URID__unmap;
    _unmap_feature.data = &_unmap;
    
    // Pre-map common URIs
    _urids.atom_Float = map_uri(LV2_ATOM__Float);
    _urids.atom_Double = map_uri(LV2_ATOM__Double);
    _urids.atom_Int = map_uri(LV2_ATOM__Int);
    _urids.atom_Long = map_uri(LV2_ATOM__Long);
    _urids.atom_Bool = map_uri(LV2_ATOM__Bool);
    _urids.atom_String = map_uri(LV2_ATOM__String);
    _urids.atom_Path = map_uri(LV2_ATOM__Path);
    _urids.atom_URI = map_uri(LV2_ATOM__URI);
    _urids.atom_URID = map_uri(LV2_ATOM__URID);
    _urids.atom_Blank = map_uri(LV2_ATOM__Blank);
    _urids.atom_Object = map_uri(LV2_ATOM__Object);
    _urids.atom_Sequence = map_uri(LV2_ATOM__Sequence);
    _urids.atom_eventTransfer = map_uri(LV2_ATOM__eventTransfer);
    _urids.patch_Set = map_uri("http://lv2plug.in/ns/ext/patch#Set");
    _urids.patch_Get = map_uri("http://lv2plug.in/ns/ext/patch#Get");
    _urids.patch_property = map_uri("http://lv2plug.in/ns/ext/patch#property");
    _urids.patch_value = map_uri("http://lv2plug.in/ns/ext/patch#value");
}

URIDMap::~URIDMap() {}

LV2_URID URIDMap::map_uri(const char* uri) {
    auto it = _uri_to_id.find(uri);
    if (it != _uri_to_id.end()) {
        return it->second;
    }
    LV2_URID id = _next_id++;
    _uri_to_id[uri] = id;
    _id_to_uri[id] = uri;
    return id;
}

const char* URIDMap::unmap_uri(LV2_URID urid) const {
    auto it = _id_to_uri.find(urid);
    return (it != _id_to_uri.end()) ? it->second.c_str() : nullptr;
}

LV2_Feature* URIDMap::urid_map_feature() {
    return &_map_feature;
}

LV2_Feature* URIDMap::urid_unmap_feature() {
    return &_unmap_feature;
}

LV2_URID URIDMap::map_cb(LV2_URID_Map_Handle handle, const char* uri) {
    return static_cast<URIDMap*>(handle)->map_uri(uri);
}

const char* URIDMap::unmap_cb(LV2_URID_Unmap_Handle handle, LV2_URID urid) {
    return static_cast<URIDMap*>(handle)->unmap_uri(urid);
}

// ============================================================================
// SimpleWorker Implementation
// ============================================================================

SimpleWorker::SimpleWorker() : _work_func(nullptr), _instance(nullptr) {}

SimpleWorker::~SimpleWorker() {}

bool SimpleWorker::schedule(uint32_t size, const void* data) {
    WorkItem item;
    item.data.resize(size);
    memcpy(item.data.data(), data, size);
    _requests.push_back(item);
    return true;
}

void SimpleWorker::emit_responses() {
    for (auto& resp : _responses) {
        // Responses would be handled here (unused for now)
        (void)resp;
    }
    _responses.clear();
}

void SimpleWorker::set_work_func(WorkFunc func, void* instance) {
    _work_func = func;
    _instance = instance;
}

// ============================================================================
// LV2Plugin Implementation
// ============================================================================

LV2Plugin::LV2Plugin(const char* plugin_uri, double sample_rate, uint32_t buffer_size)
    : _world(nullptr)
    , _plugin(nullptr)
    , _instance(nullptr)
    , _plugin_uri(plugin_uri)
    , _sample_rate(sample_rate)
    , _buffer_size(buffer_size)
    , _worker(nullptr)
    , _options(nullptr)
    , _state_iface(nullptr)
    , _worker_iface(nullptr)
{
}

LV2Plugin::~LV2Plugin() {
    if (_instance) {
        lilv_instance_free(_instance);
    }
    
    // Free atom buffers
    for (auto& port : _ports) {
        if (port.atom_buffer) {
            delete[] port.atom_buffer;
        }
    }
    
    if (_worker) {
        delete _worker;
    }
    
    if (_options) {
        delete[] _options;
    }
    
    // Note: _world should be managed externally
}

bool LV2Plugin::load() {
    // Initialize Lilv world
    _world = lilv_world_new();
    if (!_world) {
        set_error("Failed to create Lilv world");
        return false;
    }
    
    lilv_world_load_all(_world);
    
    // Find plugin
    LilvNode* uri_node = lilv_new_uri(_world, _plugin_uri.c_str());
    if (!uri_node) {
        set_error("Invalid plugin URI");
        return false;
    }
    
    const LilvPlugins* plugins = lilv_world_get_all_plugins(_world);
    _plugin = lilv_plugins_get_by_uri(plugins, uri_node);
    lilv_node_free(uri_node);
    
    if (!_plugin) {
        set_error("Plugin not found");
        return false;
    }
    
    // Initialize features
    if (!init_features()) {
        return false;
    }
    
    // Instantiate plugin
    _instance = lilv_plugin_instantiate(_plugin, _sample_rate, _features.data());
    if (!_instance) {
        set_error("Failed to instantiate plugin");
        return false;
    }
    
    // Get extension interfaces
    _state_iface = (const LV2_State_Interface*)
        lilv_instance_get_extension_data(_instance, LV2_STATE__interface);
    _worker_iface = (const LV2_Worker_Interface*)
        lilv_instance_get_extension_data(_instance, LV2_WORKER__interface);
    
    // Initialize atom forge
    lv2_atom_forge_init(&_forge, (LV2_URID_Map*)_urid_map.urid_map_feature()->data);
    
    // Discover ports
    if (!discover_ports()) {
        return false;
    }
    
    // Connect control ports
    connect_control_ports();
    
    // Allocate and connect atom ports
    if (!allocate_atom_buffers()) {
        return false;
    }
    connect_atom_ports();
    
    return true;
}

void LV2Plugin::activate() {
    if (_instance) {
        lilv_instance_activate(_instance);
    }
}

void LV2Plugin::deactivate() {
    if (_instance) {
        lilv_instance_deactivate(_instance);
    }
}

void LV2Plugin::run(uint32_t nframes) {
    if (!_instance) return;
    
    // Copy shadow data to control data
    for (auto& port : _ports) {
        if ((port.type_flags & PORT_CONTROL) && (port.type_flags & PORT_INPUT)) {
            _control_data[port.index] = _shadow_data[port.index];
        }
    }
    
    // Run plugin
    lilv_instance_run(_instance, nframes);
    
    // Clear atom input buffers for next cycle
    clear_atom_buffers();
    
    // Emit worker responses
    if (_worker) {
        _worker->emit_responses();
    }
}

uint32_t LV2Plugin::num_ports() const {
    return _plugin ? lilv_plugin_get_num_ports(_plugin) : 0;
}

uint32_t LV2Plugin::port_index(const char* symbol) const {
    auto it = _port_indices.find(symbol);
    return (it != _port_indices.end()) ? it->second : UINT32_MAX;
}

const char* LV2Plugin::port_symbol(uint32_t index) const {
    if (index < _ports.size()) {
        return _ports[index].symbol.c_str();
    }
    return nullptr;
}

float LV2Plugin::get_control(uint32_t port_index) const {
    if (port_index >= _control_data.size()) return 0.0f;
    
    const auto& port = _ports[port_index];
    if (port.type_flags & PORT_INPUT) {
        return _shadow_data[port_index];
    } else {
        return _control_data[port_index];
    }
}

void LV2Plugin::set_control(uint32_t port_index, float value) {
    if (port_index >= _shadow_data.size()) return;
    _shadow_data[port_index] = value;
}

bool LV2Plugin::is_control_port(uint32_t port_index) const {
    return port_index < _ports.size() && 
           (_ports[port_index].type_flags & PORT_CONTROL);
}

bool LV2Plugin::is_input_port(uint32_t port_index) const {
    return port_index < _ports.size() && 
           (_ports[port_index].type_flags & PORT_INPUT);
}

bool LV2Plugin::is_output_port(uint32_t port_index) const {
    return port_index < _ports.size() && 
           (_ports[port_index].type_flags & PORT_OUTPUT);
}

bool LV2Plugin::is_audio_port(uint32_t port_index) const {
    return port_index < _ports.size() && 
           (_ports[port_index].type_flags & PORT_AUDIO);
}

bool LV2Plugin::is_atom_port(uint32_t port_index) const {
    return port_index < _ports.size() && 
           (_ports[port_index].type_flags & PORT_ATOM);
}

uint32_t LV2Plugin::get_port_type_flags(uint32_t port_index) const {
    return port_index < _ports.size() ? _ports[port_index].type_flags : 0;
}

const char* LV2Plugin::get_atom_buffer_type(uint32_t port_index) const {
    if (port_index < _ports.size() && !_ports[port_index].atom_buffer_type.empty()) {
        return _ports[port_index].atom_buffer_type.c_str();
    }
    return nullptr;
}

void LV2Plugin::connect_audio_port(uint32_t port_index, float* buffer) {
    if (_instance && port_index < _ports.size()) {
        lilv_instance_connect_port(_instance, port_index, buffer);
    }
}

bool LV2Plugin::allocate_atom_buffers(uint32_t buffer_size) {
    for (auto& port : _ports) {
        if (port.type_flags & PORT_ATOM) {
            port.atom_buffer_size = buffer_size;
            port.atom_buffer = new uint8_t[buffer_size];
            if (!port.atom_buffer) {
                set_error("Failed to allocate atom buffer");
                return false;
            }
            // Initialize as empty sequence
            LV2_Atom_Sequence* seq = (LV2_Atom_Sequence*)port.atom_buffer;
            seq->atom.size = sizeof(LV2_Atom_Sequence_Body);
            seq->atom.type = _urid_map.urids().atom_Sequence;
            seq->body.unit = 0;
            seq->body.pad = 0;
        } else {
            port.atom_buffer = nullptr;
            port.atom_buffer_size = 0;
        }
    }
    return true;
}

void LV2Plugin::send_atom_path(uint32_t port_index, const char* property_uri, const char* path) {
    if (port_index >= _ports.size() || !(_ports[port_index].type_flags & PORT_ATOM)) {
        printf ("Port %u is not an atom port or index out of range\n", port_index);
        return;
    }
    
    auto& port = _ports[port_index];
    if (!port.atom_buffer) {
        printf ("Port %u atom buffer is not allocated\n", port_index);
        return;
    }
    
    LV2_URID path_type = _urid_map.urids().atom_Path;
    uint32_t path_len = strlen(path) + 1;  // Include null terminator
    
    forge_patch_set(port.atom_buffer, port.atom_buffer_size,
                   property_uri, path_type, path_len, path);
}

void LV2Plugin::send_atom_string(uint32_t port_index, const char* property_uri, const char* string) {
    if (port_index >= _ports.size() || !(_ports[port_index].type_flags & PORT_ATOM)) {
        printf ("Port %u is not an atom port or index out of range\n", port_index);
        return;
    }
    
    auto& port = _ports[port_index];
    if (!port.atom_buffer) {
        printf ("Port %u atom buffer is not allocated\n", port_index);
        return;
    }
    
    LV2_URID string_type = _urid_map.urids().atom_String;
    uint32_t string_len = strlen(string) + 1;
    
    forge_patch_set(port.atom_buffer, port.atom_buffer_size,
                   property_uri, string_type, string_len, string);
}

void LV2Plugin::send_atom_uri(uint32_t port_index, const char* property_uri, const char* uri) {
    if (port_index >= _ports.size() || !(_ports[port_index].type_flags & PORT_ATOM)) {
        return;
    }
    
    auto& port = _ports[port_index];
    if (!port.atom_buffer) {
        printf ("Port %u atom buffer is not allocated\n", port_index);
        return;
    }
    
    LV2_URID uri_type = _urid_map.urids().atom_URI;
    uint32_t uri_len = strlen(uri) + 1;
    
    forge_patch_set(port.atom_buffer, port.atom_buffer_size,
                   property_uri, uri_type, uri_len, uri);
}

void LV2Plugin::send_atom_float(uint32_t port_index, const char* property_uri, float value) {
    if (port_index >= _ports.size() || !(_ports[port_index].type_flags & PORT_ATOM)) {
        return;
    }
    
    auto& port = _ports[port_index];
    if (!port.atom_buffer) return;
    
    LV2_URID float_type = _urid_map.urids().atom_Float;
    
    forge_patch_set(port.atom_buffer, port.atom_buffer_size,
                   property_uri, float_type, sizeof(float), &value);
}

void LV2Plugin::send_atom_int(uint32_t port_index, const char* property_uri, int32_t value) {
    if (port_index >= _ports.size() || !(_ports[port_index].type_flags & PORT_ATOM)) {
        return;
    }
    
    auto& port = _ports[port_index];
    if (!port.atom_buffer) return;
    
    LV2_URID int_type = _urid_map.urids().atom_Int;
    
    forge_patch_set(port.atom_buffer, port.atom_buffer_size,
                   property_uri, int_type, sizeof(int32_t), &value);
}

void LV2Plugin::read_atom_sequence(uint32_t port_index, AtomEventCallback callback, void* user_data) {
    if (port_index >= _ports.size() || !callback) {
        return;
    }
    
    auto& port = _ports[port_index];
    if (!port.atom_buffer || !(port.type_flags & PORT_ATOM) || !(port.type_flags & PORT_OUTPUT)) {
        return;
    }
    
    const LV2_Atom_Sequence* seq = (const LV2_Atom_Sequence*)port.atom_buffer;
    
    // Iterate through all events in the sequence
    LV2_ATOM_SEQUENCE_FOREACH(seq, ev) {
        callback(user_data, ev->time.frames, &ev->body);
    }
}

bool LV2Plugin::read_patch_set(const LV2_Atom* atom, AtomProperty& prop) {
    if (!atom) return false;
    
    // Check if it's an Object/Blank atom
    if (atom->type != _urid_map.urids().atom_Object && 
        atom->type != _urid_map.urids().atom_Blank) {
        return false;
    }
    
    const LV2_Atom_Object* obj = (const LV2_Atom_Object*)atom;
    
    // Check if it's a patch:Set message
    if (obj->body.otype != _urid_map.urids().patch_Set) {
        return false;
    }
    
    // Extract property and value
    const LV2_Atom* property = nullptr;
    const LV2_Atom* value = nullptr;
    
    lv2_atom_object_get(obj,
                       _urid_map.urids().patch_property, &property,
                       _urid_map.urids().patch_value, &value,
                       0);
    
    if (!property || !value) {
        return false;
    }
    
    // Property should be a URID
    if (property->type != _urid_map.urids().atom_URID) {
        return false;
    }
    
    LV2_URID prop_urid = ((const LV2_Atom_URID*)property)->body;
    const char* prop_uri = _urid_map.unmap_uri(prop_urid);
    
    if (!prop_uri) {
        return false;
    }
    
    // Fill in the result
    prop.property_uri = prop_uri;
    prop.value_type = value->type;
    prop.value_size = value->size;
    prop.value_data = LV2_ATOM_BODY_CONST(value);
    
    return true;
}

const uint8_t* LV2Plugin::get_atom_buffer(uint32_t port_index) const {
    if (port_index < _ports.size()) {
        return _ports[port_index].atom_buffer;
    }
    return nullptr;
}

uint32_t LV2Plugin::get_atom_buffer_size(uint32_t port_index) const {
    if (port_index < _ports.size()) {
        return _ports[port_index].atom_buffer_size;
    }
    return 0;
}

const char* LV2Plugin::get_atom_type_uri(LV2_URID type) const {
    return _urid_map.unmap_uri(type);
}

bool LV2Plugin::has_property(const char* property_uri) const {
    return _properties.find(property_uri) != _properties.end();
}

Variant LV2Plugin::get_property(const char* property_uri) const {
    auto it = _properties.find(property_uri);
    return (it != _properties.end()) ? it->second : Variant();
}

void LV2Plugin::set_property(const char* property_uri, const Variant& value) {
    _properties[property_uri] = value;
    
    // TODO: Send patch:Set message to plugin if it supports it
}

bool LV2Plugin::save_state(const char* directory) {
    if (!_state_iface) return false;
    
    LV2_URID_Map* map = (LV2_URID_Map*)_urid_map.urid_map_feature()->data;
    LV2_URID_Unmap* unmap = (LV2_URID_Unmap*)_urid_map.urid_unmap_feature()->data;
    
    LilvState* state = lilv_state_new_from_instance(
        _plugin, _instance, map,
        nullptr, nullptr, nullptr, directory,
        nullptr, nullptr, 0, nullptr);
    
    if (!state) return false;
    
    lilv_state_save(_world, map, unmap,
                    state, nullptr, directory, "state.ttl");
    
    lilv_state_free(state);
    return true;
}

bool LV2Plugin::load_state(const char* directory) {
    if (!_state_iface) return false;
    
    LV2_URID_Map* map = (LV2_URID_Map*)_urid_map.urid_map_feature()->data;
    
    std::string state_file = std::string(directory) + "/state.ttl";
    LilvState* state = lilv_state_new_from_file(
        _world, map, nullptr, state_file.c_str());
    
    if (!state) return false;
    
    lilv_state_restore(state, _instance, nullptr, nullptr, 0, nullptr);
    lilv_state_free(state);
    return true;
}

const char* LV2Plugin::uri() const {
    return _plugin ? lilv_node_as_uri(lilv_plugin_get_uri(_plugin)) : nullptr;
}

const char* LV2Plugin::name() const {
    if (!_plugin) return nullptr;
    LilvNode* name = lilv_plugin_get_name(_plugin);
    const char* str = lilv_node_as_string(name);
    // Note: This is a memory leak, but keeping for simplicity
    // In production, manage this string properly
    return str;
}

uint32_t LV2Plugin::latency() const {
    // Find latency port
    for (const auto& port : _ports) {
        if ((port.type_flags & PORT_CONTROL) && 
            (port.type_flags & PORT_OUTPUT)) {
            // Check if it's a latency port
            const LilvPort* lport = lilv_plugin_get_port_by_index(_plugin, port.index);
            if (lilv_port_has_property(_plugin, lport, 
                lilv_new_uri(_world, LV2_CORE__reportsLatency))) {
                return (uint32_t)_control_data[port.index];
            }
        }
    }
    return 0;
}

bool LV2Plugin::init_features() {
    // URID Map/Unmap
    _features.push_back(_urid_map.urid_map_feature());
    _features.push_back(_urid_map.urid_unmap_feature());
    
    // Options
    int32_t min_block = 1;
    int32_t max_block = 8192;
    int32_t nominal_block = _buffer_size;
    float sample_rate_float = (float)_sample_rate;
    
    _options = new LV2_Options_Option[5];
    int idx = 0;
    
    _options[idx].context = LV2_OPTIONS_INSTANCE;
    _options[idx].subject = 0;
    _options[idx].key = _urid_map.map_uri(LV2_BUF_SIZE__minBlockLength);
    _options[idx].size = sizeof(int32_t);
    _options[idx].type = _urid_map.urids().atom_Int;
    _options[idx].value = &min_block;
    idx++;
    
    _options[idx].context = LV2_OPTIONS_INSTANCE;
    _options[idx].subject = 0;
    _options[idx].key = _urid_map.map_uri(LV2_BUF_SIZE__maxBlockLength);
    _options[idx].size = sizeof(int32_t);
    _options[idx].type = _urid_map.urids().atom_Int;
    _options[idx].value = &max_block;
    idx++;
    
    _options[idx].context = LV2_OPTIONS_INSTANCE;
    _options[idx].subject = 0;
    _options[idx].key = _urid_map.map_uri(LV2_BUF_SIZE__nominalBlockLength);
    _options[idx].size = sizeof(int32_t);
    _options[idx].type = _urid_map.urids().atom_Int;
    _options[idx].value = &nominal_block;
    idx++;
    
    _options[idx].context = LV2_OPTIONS_INSTANCE;
    _options[idx].subject = 0;
    _options[idx].key = _urid_map.map_uri(LV2_CORE__sampleRate);
    _options[idx].size = sizeof(float);
    _options[idx].type = _urid_map.urids().atom_Float;
    _options[idx].value = &sample_rate_float;
    idx++;
    
    _options[idx].context = LV2_OPTIONS_INSTANCE;
    _options[idx].subject = 0;
    _options[idx].key = 0;
    _options[idx].size = 0;
    _options[idx].type = 0;
    _options[idx].value = nullptr;
    
    _options_feature.URI = LV2_OPTIONS__options;
    _options_feature.data = _options;
    _features.push_back(&_options_feature);
    
    // Log
    _log.handle = this;
    _log.printf = log_printf_cb;
    _log.vprintf = log_vprintf_cb;
    _log_feature.URI = LV2_LOG__log;
    _log_feature.data = &_log;
    _features.push_back(&_log_feature);
    
    // Worker
    LilvNode* worker_uri = lilv_new_uri(_world, LV2_WORKER__schedule);
    if (lilv_plugin_has_feature(_plugin, worker_uri)) {
        _worker = new SimpleWorker();
        _worker_schedule.handle = _worker;
        _worker_schedule.schedule_work = work_schedule_cb;
        _worker_feature.URI = LV2_WORKER__schedule;
        _worker_feature.data = &_worker_schedule;
        _features.push_back(&_worker_feature);
    }
    lilv_node_free(worker_uri);
    
    // Null terminator
    _features.push_back(nullptr);
    
    return true;
}

bool LV2Plugin::discover_ports() {
    uint32_t n_ports = lilv_plugin_get_num_ports(_plugin);
    _ports.resize(n_ports);
    _control_data.resize(n_ports, 0.0f);
    _shadow_data.resize(n_ports, 0.0f);
    
    LilvNode* lv2_AudioPort = lilv_new_uri(_world, LV2_CORE__AudioPort);
    LilvNode* lv2_ControlPort = lilv_new_uri(_world, LV2_CORE__ControlPort);
    LilvNode* lv2_InputPort = lilv_new_uri(_world, LV2_CORE__InputPort);
    LilvNode* lv2_OutputPort = lilv_new_uri(_world, LV2_CORE__OutputPort);
    LilvNode* atom_AtomPort = lilv_new_uri(_world, LV2_ATOM__AtomPort);
    LilvNode* atom_bufferType = lilv_new_uri(_world, LV2_ATOM__bufferType);
    
    for (uint32_t i = 0; i < n_ports; i++) {
        const LilvPort* port = lilv_plugin_get_port_by_index(_plugin, i);
        PortInfo& info = _ports[i];
        info.index = i;
        info.type_flags = 0;
        info.buffer = nullptr;
        
        // Get symbol
        const LilvNode* sym = lilv_port_get_symbol(_plugin, port);
        info.symbol = lilv_node_as_string(sym);
        _port_indices[info.symbol] = i;
        
        // Initialize atom port fields
        info.atom_buffer = nullptr;
        info.atom_buffer_size = 0;
        
        // Determine type
        if (lilv_port_is_a(_plugin, port, lv2_AudioPort)) {
            info.type_flags |= PORT_AUDIO;
        }
        if (lilv_port_is_a(_plugin, port, lv2_ControlPort)) {
            info.type_flags |= PORT_CONTROL;
        }
        if (lilv_port_is_a(_plugin, port, lv2_InputPort)) {
            info.type_flags |= PORT_INPUT;
        }
        if (lilv_port_is_a(_plugin, port, lv2_OutputPort)) {
            info.type_flags |= PORT_OUTPUT;
        }
        if (lilv_port_is_a(_plugin, port, atom_AtomPort)) {
            info.type_flags |= PORT_ATOM;
            
            // Get atom:bufferType if specified
            LilvNodes* buffer_types = lilv_port_get_value(_plugin, port, atom_bufferType);
            if (buffer_types) {
                const LilvNode* buffer_type = lilv_nodes_get_first(buffer_types);
                if (buffer_type && lilv_node_is_uri(buffer_type)) {
                    info.atom_buffer_type = lilv_node_as_uri(buffer_type);
                }
                lilv_nodes_free(buffer_types);
            }
        }
        
        // Get default value for control ports
        if (info.type_flags & PORT_CONTROL) {
            LilvNode* def = nullptr;
            lilv_port_get_range(_plugin, port, &def, nullptr, nullptr);
            info.default_value = def ? lilv_node_as_float(def) : 0.0f;
            _shadow_data[i] = info.default_value;
            lilv_node_free(def);
        }
    }
    
    lilv_node_free(atom_bufferType);
    lilv_node_free(atom_AtomPort);
    lilv_node_free(lv2_OutputPort);
    lilv_node_free(lv2_InputPort);
    lilv_node_free(lv2_ControlPort);
    lilv_node_free(lv2_AudioPort);
    
    return true;
}

void LV2Plugin::connect_control_ports() {
    for (auto& port : _ports) {
        if (port.type_flags & PORT_CONTROL) {
            lilv_instance_connect_port(_instance, port.index, 
                                      &_control_data[port.index]);
        }
    }
}

void LV2Plugin::connect_atom_ports() {
    for (auto& port : _ports) {
        if ((port.type_flags & PORT_ATOM) && port.atom_buffer) {
            lilv_instance_connect_port(_instance, port.index, port.atom_buffer);
        }
    }
}

void LV2Plugin::clear_atom_buffers() {
    for (auto& port : _ports) {
        if ((port.type_flags & PORT_ATOM) && 
            (port.type_flags & PORT_INPUT) && 
            port.atom_buffer) {
            // Reset to empty sequence
            LV2_Atom_Sequence* seq = (LV2_Atom_Sequence*)port.atom_buffer;
            seq->atom.size = sizeof(LV2_Atom_Sequence_Body);
            seq->atom.type = _urid_map.urids().atom_Sequence;
            seq->body.unit = 0;
            seq->body.pad = 0;
        }
    }
}

bool LV2Plugin::forge_patch_set(uint8_t* buffer, uint32_t buffer_size,
                                const char* property_uri, LV2_URID value_type,
                                uint32_t value_size, const void* value) {
    // Set up forge to write to buffer
    LV2_Atom_Forge_Frame frame;
    lv2_atom_forge_set_buffer(&_forge, buffer, buffer_size);
    
    // Start sequence
    lv2_atom_forge_sequence_head(&_forge, &frame, 0);
    
    // Add patch:Set message at frame 0
    LV2_Atom_Forge_Frame set_frame;
    lv2_atom_forge_frame_time(&_forge, 0);
    lv2_atom_forge_object(&_forge, &set_frame, 0, _urid_map.urids().patch_Set);
    
    // Add patch:property
    LV2_URID prop_urid = _urid_map.map_uri(property_uri);
    lv2_atom_forge_key(&_forge, _urid_map.urids().patch_property);
    lv2_atom_forge_urid(&_forge, prop_urid);
    
    // Add patch:value
    lv2_atom_forge_key(&_forge, _urid_map.urids().patch_value);
    lv2_atom_forge_atom(&_forge, value_size, value_type);
    lv2_atom_forge_write(&_forge, value, value_size);
    
    // Close frames
    lv2_atom_forge_pop(&_forge, &set_frame);
    lv2_atom_forge_pop(&_forge, &frame);
    
    return true;
}

void LV2Plugin::set_error(const char* msg) {
    _error = msg;
    fprintf(stderr, "LV2 Error: %s\n", msg);
}

LV2_Worker_Status LV2Plugin::work_schedule_cb(LV2_Worker_Schedule_Handle handle,
                                               uint32_t size, const void* data) {
    SimpleWorker* worker = static_cast<SimpleWorker*>(handle);
    return worker->schedule(size, data) ? LV2_WORKER_SUCCESS : LV2_WORKER_ERR_UNKNOWN;
}

int LV2Plugin::log_printf_cb(LV2_Log_Handle handle, LV2_URID type,
                             const char* fmt, ...) {
    (void)handle; (void)type;
    va_list args;
    va_start(args, fmt);
    int ret = vprintf(fmt, args);
    va_end(args);
    return ret;
}

int LV2Plugin::log_vprintf_cb(LV2_Log_Handle handle, LV2_URID type,
                              const char* fmt, va_list args) {
    (void)handle; (void)type;
    return vprintf(fmt, args);
}

// ============================================================================
// Utility Functions
// ============================================================================

LilvWorld* init_lv2_world() {
    LilvWorld* world = lilv_world_new();
    if (world) {
        lilv_world_load_all(world);
    }
    return world;
}

void free_lv2_world(LilvWorld* world) {
    if (world) {
        lilv_world_free(world);
    }
}

std::vector<std::string> get_plugin_list(LilvWorld* world) {
    std::vector<std::string> plugins;
    if (!world) return plugins;
    
    const LilvPlugins* lilv_plugins = lilv_world_get_all_plugins(world);
    LILV_FOREACH(plugins, i, lilv_plugins) {
        const LilvPlugin* p = lilv_plugins_get(lilv_plugins, i);
        const LilvNode* uri = lilv_plugin_get_uri(p);
        plugins.push_back(lilv_node_as_uri(uri));
    }
    
    return plugins;
}

std::string get_plugin_name(LilvWorld* world, const char* uri) {
    if (!world || !uri) return "";
    
    LilvNode* uri_node = lilv_new_uri(world, uri);
    if (!uri_node) return "";
    
    const LilvPlugins* plugins = lilv_world_get_all_plugins(world);
    const LilvPlugin* plugin = lilv_plugins_get_by_uri(plugins, uri_node);
    lilv_node_free(uri_node);
    
    if (!plugin) return "";
    
    LilvNode* name = lilv_plugin_get_name(plugin);
    std::string result = lilv_node_as_string(name);
    lilv_node_free(name);
    
    return result;
}

} // namespace LV2SimpleHost
