// Host implementations of the Arduino / ESP-IDF calls used by the UI code.
//
// Time is virtual: in headless mode delay() advances the clock without
// sleeping, so screenshots are fast and repeatable. In window mode the clock
// follows the wall clock and delay() really sleeps.
#include "Arduino.h"
#include "WiFi.h"
#include "sim_clock.h"
#include <chrono>
#include <thread>

int sim_log_verbose = 0;

static bool g_virtual = false;
static uint64_t g_virtualMs = 0;
static const auto g_start = std::chrono::steady_clock::now();

void sim_clock_set_virtual(bool on) { g_virtual = on; }
bool sim_clock_is_virtual(void) { return g_virtual; }
void sim_clock_advance(uint32_t ms) { g_virtualMs += ms; }

unsigned long millis(void) {
    if (g_virtual) return (unsigned long)g_virtualMs;
    return (unsigned long)std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - g_start).count();
}
unsigned long micros(void) { return millis() * 1000UL; }
void delay(uint32_t ms) {
    if (g_virtual) { g_virtualMs += ms; return; }
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}
void initArduino(void) {}
void vTaskDelay(TickType_t ticks) { delay(ticks); }
TickType_t xTaskGetTickCount(void) { return (TickType_t)millis(); }
int64_t esp_timer_get_time(void) { return (int64_t)millis() * 1000; }

void esp_restart(void) {
    fprintf(stderr, "[sim] esp_restart() called; exiting\n");
    exit(3);
}
const char* esp_err_to_name(esp_err_t code) {
    switch (code) {
        case ESP_OK: return "ESP_OK";
        case ESP_FAIL: return "ESP_FAIL";
        default: return "ESP_ERR";
    }
}

int HardwareSerial::printf(const char* fmt, ...) {
    if (!sim_log_verbose) return 0;
    va_list ap; va_start(ap, fmt);
    int n = vfprintf(stdout, fmt, ap);
    va_end(ap);
    return n;
}
void HardwareSerial::out(const char* fmt, ...) {
    if (!sim_log_verbose) return;
    va_list ap; va_start(ap, fmt);
    vfprintf(stdout, fmt, ap);
    va_end(ap);
}

int HardwareSerial::available() {
    if (rxPos_ >= rxLen_ || millis() < rxReadyAt_) return 0;
    return (int)(rxLen_ - rxPos_);
}
int HardwareSerial::read() { return available() ? rx_[rxPos_++] : -1; }
size_t HardwareSerial::readBytes(uint8_t* buf, size_t n) {
    size_t i = 0;
    while (i < n && available()) buf[i++] = (uint8_t)read();
    return i;
}
size_t HardwareSerial::write(const uint8_t* buf, size_t n) {
    if (!simBapPeer) return n;
    // Frame: preamble(2) reg(1) len(1) data(len) crc(2)
    if (n >= 6) {
        if (sim_log_verbose) fprintf(stderr, "[sim] BAP write reg 0x%02X len %u\n", buf[2], buf[3]);
        // Reply after a short delay; BAP.cpp drains the RX buffer before it waits.
        rx_[0] = buf[n - 2];
        rx_[1] = buf[n - 1];
        rxLen_ = 2; rxPos_ = 0;
        rxReadyAt_ = millis() + 2;
    }
    return n;
}

HardwareSerial Serial;
HardwareSerial Serial0;
HardwareSerial Serial2 = [] { HardwareSerial s; s.simBapPeer = true; return s; }();
EspClass ESP;
SimWifiState simWifi;
WiFiClass WiFi;
