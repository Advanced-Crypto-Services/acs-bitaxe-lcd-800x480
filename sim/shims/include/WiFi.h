// Host shim for WiFi. Connection state and SSID come from the active fixture.
#pragma once
#include "Arduino.h"
typedef enum { WL_IDLE_STATUS = 0, WL_NO_SSID_AVAIL = 1, WL_CONNECTED = 3, WL_CONNECT_FAILED = 4, WL_DISCONNECTED = 6 } wl_status_t;
typedef enum { WIFI_OFF = 0, WIFI_STA = 1, WIFI_AP = 2, WIFI_AP_STA = 3 } wifi_mode_t;

class IPAddress {
public:
    IPAddress() {}
    explicit IPAddress(const char* s) : ip_(s ? s : "") {}
    String toString() const { return String(ip_.c_str()); }
private:
    std::string ip_;
};

struct SimWifiState {
    bool connected = true;
    char ssid[33] = "ACS-Lab";
    char ip[16] = "192.168.1.50";
    int scanCount = 0;
    char scanSsid[8][33] = {};
    int32_t scanRssi[8] = {};
};
extern SimWifiState simWifi;

class WiFiClass {
public:
    wl_status_t status() { return simWifi.connected ? WL_CONNECTED : WL_DISCONNECTED; }
    bool mode(wifi_mode_t) { return true; }
    bool disconnect(bool = false) { return true; }
    wl_status_t begin(const char*, const char* = nullptr) { return status(); }
    IPAddress localIP() { return IPAddress(simWifi.ip); }
    String SSID() { return String(simWifi.ssid); }
    String SSID(int i) { return String(i < simWifi.scanCount ? simWifi.scanSsid[i] : ""); }
    int32_t RSSI() { return -55; }
    int32_t RSSI(int i) { return i < simWifi.scanCount ? simWifi.scanRssi[i] : -100; }
    int16_t scanNetworks(bool = false, bool = false) { return (int16_t)simWifi.scanCount; }
    void scanDelete() {}
    bool setHostname(const char*) { return true; }
};
extern WiFiClass WiFi;
