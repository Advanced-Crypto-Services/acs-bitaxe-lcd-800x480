// In-memory NVS keyed by "namespace/key". Optional JSON persistence.
#include "nvs_flash.h"
#include "cJSON.h"
#include <map>
#include <string>
#include <vector>
#include <cstring>
#include <cstdio>

namespace {
struct Value { bool isStr; std::string s; uint32_t u; };
std::map<std::string, Value> g_store;
std::vector<std::string> g_handles;  // handle - 1 => namespace
const char* g_file = nullptr;

std::string k(nvs_handle_t h, const char* key) {
    if (h == 0 || h > g_handles.size()) return std::string("?/") + key;
    return g_handles[h - 1] + "/" + key;
}
void save() {
    if (!g_file) return;
    cJSON* root = cJSON_CreateObject();
    for (auto& [key, v] : g_store) {
        if (v.isStr) cJSON_AddStringToObject(root, key.c_str(), v.s.c_str());
        else cJSON_AddNumberToObject(root, key.c_str(), v.u);
    }
    char* txt = cJSON_Print(root);
    if (FILE* f = fopen(g_file, "w")) { fputs(txt, f); fclose(f); }
    cJSON_free(txt);
    cJSON_Delete(root);
}
template <typename T> esp_err_t getNum(nvs_handle_t h, const char* key, T* out) {
    auto it = g_store.find(k(h, key));
    if (it == g_store.end() || it->second.isStr) return ESP_ERR_NVS_NOT_FOUND;
    *out = (T)it->second.u;
    return ESP_OK;
}
esp_err_t setNum(nvs_handle_t h, const char* key, uint32_t v) {
    g_store[k(h, key)] = Value{false, "", v};
    return ESP_OK;
}
}  // namespace

// Seed or override a value before the UI starts ("namespace/key").
void sim_nvs_set_str(const char* nsKey, const char* v) { g_store[nsKey] = Value{true, v, 0}; }
void sim_nvs_set_u32(const char* nsKey, uint32_t v) { g_store[nsKey] = Value{false, "", v}; }
void sim_nvs_load_file(const char* path) {
    g_file = path;
    FILE* f = fopen(path, "rb");
    if (!f) return;
    std::string txt; char buf[4096]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) txt.append(buf, n);
    fclose(f);
    cJSON* root = cJSON_Parse(txt.c_str());
    for (cJSON* it = root ? root->child : nullptr; it; it = it->next) {
        if (cJSON_IsString(it)) sim_nvs_set_str(it->string, it->valuestring);
        else if (cJSON_IsNumber(it)) sim_nvs_set_u32(it->string, (uint32_t)it->valuedouble);
    }
    cJSON_Delete(root);
}

extern "C" {
esp_err_t nvs_flash_init(void) { return ESP_OK; }
esp_err_t nvs_flash_erase(void) { g_store.clear(); save(); return ESP_OK; }
esp_err_t nvs_open(const char* ns, nvs_open_mode_t, nvs_handle_t* out) {
    for (size_t i = 0; i < g_handles.size(); ++i)
        if (g_handles[i] == ns) { *out = (nvs_handle_t)(i + 1); return ESP_OK; }
    g_handles.push_back(ns);
    *out = (nvs_handle_t)g_handles.size();
    return ESP_OK;
}
void nvs_close(nvs_handle_t) {}
esp_err_t nvs_commit(nvs_handle_t) { save(); return ESP_OK; }
esp_err_t nvs_erase_all(nvs_handle_t h) {
    std::string prefix = k(h, "");
    for (auto it = g_store.begin(); it != g_store.end();)
        it = it->first.rfind(prefix, 0) == 0 ? g_store.erase(it) : std::next(it);
    return ESP_OK;
}
esp_err_t nvs_erase_key(nvs_handle_t h, const char* key) { g_store.erase(k(h, key)); return ESP_OK; }
esp_err_t nvs_set_str(nvs_handle_t h, const char* key, const char* v) { g_store[k(h, key)] = Value{true, v ? v : "", 0}; return ESP_OK; }
esp_err_t nvs_get_str(nvs_handle_t h, const char* key, char* out, size_t* len) {
    auto it = g_store.find(k(h, key));
    if (it == g_store.end() || !it->second.isStr) return ESP_ERR_NVS_NOT_FOUND;
    size_t need = it->second.s.size() + 1;
    if (!out) { *len = need; return ESP_OK; }
    if (*len < need) return ESP_ERR_INVALID_ARG;
    memcpy(out, it->second.s.c_str(), need);
    *len = need;
    return ESP_OK;
}
esp_err_t nvs_set_u8(nvs_handle_t h, const char* key, uint8_t v) { return setNum(h, key, v); }
esp_err_t nvs_get_u8(nvs_handle_t h, const char* key, uint8_t* v) { return getNum(h, key, v); }
esp_err_t nvs_set_u16(nvs_handle_t h, const char* key, uint16_t v) { return setNum(h, key, v); }
esp_err_t nvs_get_u16(nvs_handle_t h, const char* key, uint16_t* v) { return getNum(h, key, v); }
esp_err_t nvs_set_u32(nvs_handle_t h, const char* key, uint32_t v) { return setNum(h, key, v); }
esp_err_t nvs_get_u32(nvs_handle_t h, const char* key, uint32_t* v) { return getNum(h, key, v); }
esp_err_t nvs_set_i32(nvs_handle_t h, const char* key, int32_t v) { return setNum(h, key, (uint32_t)v); }
esp_err_t nvs_get_i32(nvs_handle_t h, const char* key, int32_t* v) { return getNum(h, key, v); }
}
