// Replaces main/mempoolAPI.c. MEMPOOL_STATE is filled from the fixture.
#include "mempoolAPI.h"
#include <cstring>
MempoolApiState MEMPOOL_STATE;
extern "C" {
void initializeResponseBuffer(void) {}
void initializeMempoolState(void) {}
MempoolApiState* getMempoolState(void) { return &MEMPOOL_STATE; }
esp_err_t mempool_api_price(void) { return ESP_OK; }
esp_err_t mempool_api_network_hashrate(void) { return ESP_OK; }
esp_err_t mempool_api_network_difficulty_adjustement(void) { return ESP_OK; }
esp_err_t mempool_api_block_tip_height(void) { return ESP_OK; }
esp_err_t mempool_api_network_recommended_fee(void) { return ESP_OK; }
esp_err_t mempool_api_address_valid(const char*) { return ESP_OK; }
esp_err_t mempool_api_network_summary(void) { return ESP_OK; }
}
