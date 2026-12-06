#pragma once
// In-memory NVS. Values persist to a JSON file when SIM_NVS_FILE is set.
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
typedef uint32_t nvs_handle_t;
typedef nvs_handle_t nvs_handle;
typedef enum { NVS_READONLY, NVS_READWRITE } nvs_open_mode_t;
#define ESP_ERR_NVS_BASE 0x1100
#define ESP_ERR_NVS_NOT_FOUND (ESP_ERR_NVS_BASE + 0x02)
#define ESP_ERR_NVS_NO_FREE_PAGES (ESP_ERR_NVS_BASE + 0x0d)
#define ESP_ERR_NVS_NEW_VERSION_FOUND (ESP_ERR_NVS_BASE + 0x10)
#ifdef __cplusplus
extern "C" {
#endif
esp_err_t nvs_open(const char* ns, nvs_open_mode_t mode, nvs_handle_t* out);
void nvs_close(nvs_handle_t h);
esp_err_t nvs_commit(nvs_handle_t h);
esp_err_t nvs_erase_all(nvs_handle_t h);
esp_err_t nvs_erase_key(nvs_handle_t h, const char* key);
esp_err_t nvs_set_str(nvs_handle_t h, const char* key, const char* value);
esp_err_t nvs_get_str(nvs_handle_t h, const char* key, char* out, size_t* len);
esp_err_t nvs_set_u8(nvs_handle_t h, const char* key, uint8_t v);
esp_err_t nvs_get_u8(nvs_handle_t h, const char* key, uint8_t* v);
esp_err_t nvs_set_u16(nvs_handle_t h, const char* key, uint16_t v);
esp_err_t nvs_get_u16(nvs_handle_t h, const char* key, uint16_t* v);
esp_err_t nvs_set_u32(nvs_handle_t h, const char* key, uint32_t v);
esp_err_t nvs_get_u32(nvs_handle_t h, const char* key, uint32_t* v);
esp_err_t nvs_set_i32(nvs_handle_t h, const char* key, int32_t v);
esp_err_t nvs_get_i32(nvs_handle_t h, const char* key, int32_t* v);
#ifdef __cplusplus
}
#endif
