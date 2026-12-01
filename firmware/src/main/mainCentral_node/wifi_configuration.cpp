#include <Arduino.h>
#include <Preferences.h>
#include <esp_wifi.h>
#include <WiFi.h>
#include "../../../webpage/webPage.h"
#include "common.h"

extern Preferences preferences;

String savedSsid = "";
String savedPass = "";
String savedMqtt = "";

const char* MQTT_SERVER   = "192.168.123.8";
const char* AP_SSID = "ESP32_Central_Config";
const char* AP_PASS = "12345678";

void checkBootButtonHold() {
    static TickType_t pressStartTick = 0;
    static bool isPressing = false;

    if (digitalRead(BOOT_BTN_PIN) == LOW) {
        if (!isPressing) {
            isPressing = true;
            pressStartTick = xTaskGetTickCount();
            Serial.println("[Button] Pressing BOOT...");
        } else if ((xTaskGetTickCount() - pressStartTick) >= pdMS_TO_TICKS(3000)) {
            Serial.println("[Button] Done 3s! Access to Web Configuration...");
            // Open the memory in NVS of ESP32 with namespace is "wifi-cfg"
            // "false" is Read and Write
            preferences.begin("wifi-cfg", false);
            // Write the value is "true" in memory with namespace "force_ap"
            preferences.putBool("force_ap", true);
            preferences.end();
            ESP.restart();
        }
    } else {
        isPressing = false;
    }
}

void setupWiFi() {
    preferences.begin("wifi-cfg", true);
    savedSsid = preferences.getString("ssid", "");
    savedPass = preferences.getString("pass", "");
    savedMqtt = preferences.getString("mqtt", MQTT_SERVER);
    bool forceAp = preferences.getBool("force_ap", false);
    preferences.end();

    if (forceAp) {
        preferences.begin("wifi-cfg", false);
        preferences.putBool("force_ap", false);
        preferences.end();
        startConfigPortal();
    }
    if (savedSsid == "") {
        Serial.println("[Wi-Fi] No data of Wifi in memory.");
        startConfigPortal();
    }

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(savedSsid.c_str(), savedPass.c_str());

    Serial.printf("[Wi-Fi] Connecting to '%s'", savedSsid.c_str());
    unsigned long startAttempt = millis();

    while (WiFi.status() != WL_CONNECTED && (millis() - startAttempt) < 15000) {
        delay(500);
        Serial.print(".");
    }

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("\n[Wi-Fi] Failed Connection!");
        startConfigPortal();
    }

    esp_wifi_set_ps(WIFI_PS_NONE);
    Serial.printf("\n[Wi-Fi] IP: %s | Channel: %d\n",
                  WiFi.localIP().toString().c_str(), WiFi.channel());
}
