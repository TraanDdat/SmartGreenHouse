#include "../../../webpage/webPage.h"
#include <Arduino.h>
#include <WebServer.h>

WebServer server(80);

void handleRoot() {
    String page = CONFIG_HTML;
    page.replace("%MQTT_IP%", savedMqtt);
    server.send(200, "text/html", page);
}

void handleSave() {
    if (server.hasArg("ssid")) {
        String newSsid = server.arg("ssid");
        String newPass = server.arg("pass");
        String newMqtt = server.arg("mqtt");
        if (newPass.length() == 0 && newSsid == savedSsid) {
            newPass = savedPass;
        }
        preferences.begin("wifi-cfg", false);
        preferences.putString("ssid", newSsid);
        preferences.putString("pass", newPass);
        preferences.putString("mqtt", newMqtt);
        preferences.putBool("force_ap", false); 
        preferences.end();

        server.send(200, "text/html",
                    "<h3 style='font-family:Arial;text-align:center;margin-top:50px;'>Da luu cau hinh! ESP32 dang khoi dong lai...</h3>");
        delay(1500);
        ESP.restart();
    } else {
        server.send(400, "text/plain", "Thieu thong tin SSID!");
    }
}

void startConfigPortal() {
    Serial.println("\n[Portal] Chuyen sang che do cau hinh Wi-Fi!");
    Serial.printf("[Portal] Ket noi Wi-Fi: %s | Pass: %s\n", AP_SSID, AP_PASS);
    Serial.println("[Portal] Mo trinh duyet truy cap: http://192.168.4.1");

    WiFi.disconnect(true);
    delay(200);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);

    server.on("/", HTTP_GET, handleRoot);
    server.on("/save", HTTP_POST, handleSave);
    server.begin();

    while (true) {
        handleOtaRollbackCheck();
        server.handleClient();
        delay(5);
    }
}