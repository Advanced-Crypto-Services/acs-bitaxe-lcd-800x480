#pragma once
#include "Arduino.h"
// The setup web server does not run in the simulator.
class WebServer {
public:
    explicit WebServer(int port = 80) { (void)port; }
    void begin() {}
    void handleClient() {}
    bool hasArg(const char*) { return false; }
    String arg(const char*) { return String(); }
    void send(int, const char* = "", const String& = String()) {}
    void sendHeader(const char*, const char*, bool = false) {}
};
