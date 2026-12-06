// Host shim for the subset of the Arduino-ESP32 API used by the LCD UI code.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <time.h>
#ifdef __cplusplus
#include <string>
#endif
#include "esp_err.h"
#include "esp_log.h"
#include "esp_attr.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#ifndef __min
#define __min(a, b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef __max
#define __max(a, b) (((a) > (b)) ? (a) : (b))
#endif
#define PROGMEM
#define PGM_P const char*
#define strcpy_P strcpy
#define strlen_P strlen
#define pgm_read_byte(addr) (*(const unsigned char*)(addr))
#define pgm_read_word(addr) (*(const unsigned short*)(addr))
#define pgm_read_ptr(addr) (*(void* const*)(addr))
#define F(s) (s)
#define SERIAL_8N1 0x800001c
#define HIGH 1
#define LOW 0
typedef uint8_t byte;
typedef bool boolean;

#ifdef __cplusplus
extern "C" {
#endif
unsigned long millis(void);
unsigned long micros(void);
void delay(uint32_t ms);
void initArduino(void);
static inline void yield(void) {}
#ifdef __cplusplus
}

class String : public std::string {
public:
    String() {}
    String(const char* s) : std::string(s ? s : "") {}
    String(const std::string& s) : std::string(s) {}
    String(char c) : std::string(1, c) {}
    String(int v) : std::string(std::to_string(v)) {}
    String(unsigned v) : std::string(std::to_string(v)) {}
    String(long v) : std::string(std::to_string(v)) {}
    String(unsigned long v) : std::string(std::to_string(v)) {}
    String(float v, int dp = 2) { char b[32]; snprintf(b, sizeof b, "%.*f", dp, v); assign(b); }
    String(double v, int dp = 2) { char b[32]; snprintf(b, sizeof b, "%.*f", dp, v); assign(b); }
    bool isEmpty() const { return empty(); }
    unsigned int length() const { return (unsigned)size(); }
    int toInt() const { return atoi(c_str()); }
    float toFloat() const { return (float)atof(c_str()); }
    bool equals(const String& o) const { return *this == o; }
};
inline bool operator==(const String& a, const char* b) { return std::string(a) == (b ? b : ""); }
inline bool operator!=(const String& a, const char* b) { return !(a == b); }
inline bool operator==(const char* a, const String& b) { return b == a; }
inline bool operator!=(const char* a, const String& b) { return !(b == a); }

class HardwareSerial {
public:
    void begin(unsigned long, uint32_t = SERIAL_8N1, int8_t = -1, int8_t = -1) {}
    void end() {}
    int available();
    int read();
    size_t readBytes(uint8_t* buf, size_t n);
    size_t write(const uint8_t* buf, size_t n);
    size_t write(uint8_t b) { return write(&b, 1); }
    // Serial2 acts as the miner end of the BAP link: it ACKs each frame by
    // echoing its CRC, like esp-miner does, and logs the register written.
    bool simBapPeer = false;
    void flush() {}
    explicit operator bool() const { return true; }
    int printf(const char* fmt, ...) __attribute__((format(printf, 2, 3)));
    void print(const char* s) { out("%s", s); }
    void print(const String& s) { out("%s", s.c_str()); }
    void print(char c) { out("%c", c); }
    void print(int v) { out("%d", v); }
    void print(unsigned v) { out("%u", v); }
    void print(long v) { out("%ld", v); }
    void print(unsigned long v) { out("%lu", v); }
    void print(double v, int dp = 2) { out("%.*f", dp, v); }
    void println() { out("\n"); }
    template <typename T> void println(T v) { print(v); println(); }
    void println(double v, int dp) { print(v, dp); println(); }
private:
    void out(const char* fmt, ...) __attribute__((format(printf, 2, 3)));
    uint8_t rx_[64] = {};
    size_t rxLen_ = 0, rxPos_ = 0;
    unsigned long rxReadyAt_ = 0;
};
extern HardwareSerial Serial;
extern HardwareSerial Serial0;
extern HardwareSerial Serial2;

class EspClass {
public:
    uint32_t getFreeHeap() { return 256 * 1024; }
    uint32_t getMinFreeHeap() { return 200 * 1024; }
    uint32_t getFreePsram() { return 8 * 1024 * 1024; }
    void restart() { esp_restart(); }
};
extern EspClass ESP;
#endif
