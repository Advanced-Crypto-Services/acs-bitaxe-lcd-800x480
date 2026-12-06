// Replaces main/wifiFeatures.cpp, main/httpServer.cpp and main/lcdSettings.cpp.
#include "wifiFeatures.h"
#include "httpServer.h"
#include "lcdSettings.h"

// wifiFeatures.cpp
static WifiNetworkScan g_networks[8];
static uint16_t g_networkCount = 0;
WifiNetworkScan* storedNetworks = g_networks;
uint16_t* storedNetworkCount = &g_networkCount;
void inistialiseWifiScanBuffers() {}
void listNetworks() {
    g_networkCount = (uint16_t)simWifi.scanCount;
    for (int i = 0; i < simWifi.scanCount && i < 8; ++i) {
        strncpy(g_networks[i].ssid, simWifi.scanSsid[i], sizeof g_networks[i].ssid - 1);
        g_networks[i].rssi = simWifi.scanRssi[i];
    }
}
void reconnectWifi() {}

// httpServer.cpp
WebServer* setupServer = new WebServer(80);
String setupBTCAddress;
void setupWebServer() {}

// lcdSettings.cpp
bool backlightPWM = true;
static uint8_t g_brightness = 100;
void initializeIOExpander(void) {}
void setBrightness(uint8_t value) { g_brightness = value; }
uint8_t getBrightness(void) { return g_brightness; }
