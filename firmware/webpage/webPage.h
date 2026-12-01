#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

extern Preferences preferences;
extern WebServer server;
extern String savedSsid;
extern String savedPass;
extern String savedMqtt;
extern const char* AP_SSID;
extern const char* AP_PASS;
extern void handleOtaRollbackCheck();

const char CONFIG_HTML[] = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Cau hinh ESP32 Central</title>
  <style>
    body { font-family: Arial, sans-serif; background: #f2f4f8; display: flex; justify-content: center; align-items: center; height: 100vh; margin: 0; }
    .card { background: #fff; padding: 24px; border-radius: 10px; box-shadow: 0 4px 12px rgba(0,0,0,0.1); width: 100%; max-width: 360px; }
    h2 { margin-top: 0; color: #1a202c; text-align: center; }
    label { display: block; margin-top: 12px; font-weight: bold; font-size: 14px; color: #4a5568; }
    input { width: 100%; padding: 10px; margin-top: 5px; border: 1px solid #cbd5e0; border-radius: 6px; box-sizing: border-box; font-size: 15px; }
    button { width: 100%; padding: 12px; margin-top: 20px; background: #2b6cb0; color: #fff; border: none; border-radius: 6px; font-size: 16px; font-weight: bold; cursor: pointer; }
    button:hover { background: #2c5282; }
  </style>
</head>
<body>
  <div class="card">
    <h2>Cau hinh ESP32 Central</h2>
    <form action="/save" method="POST">
      <label>Ten Wi-Fi (SSID 2.4GHz):</label>
      <input type="text" name="ssid" placeholder="Nhap ten Wi-Fi..." required>
      <label>Mat khau Wi-Fi:</label>
      <input type="password" name="pass" placeholder="Nhap mat khau Wi-Fi...">
      <label>IP PC Mosquitto Broker:</label>
      <input type="text" name="mqtt" value="%MQTT_IP%" required>
      <button type="submit">Luu & Khoi dong lai</button>
    </form>
  </div>
</body>
</html>
)rawliteral";

void startConfigPortal();