#pragma once
#include "Arduino.h"
struct WiFiStub {
  bool isConnected() { return true; }
  int RSSI() { return -57; }
  String localIP() { return {"192.168.1.20"}; }
  String SSID() { return {"your Wi-Fi"}; }
};
extern WiFiStub WiFi;
