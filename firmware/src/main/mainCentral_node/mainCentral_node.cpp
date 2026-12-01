#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <esp_wifi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "../../../webpage/webPage.h"
#include <HTTPClient.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include <esp_partition.h>
#include "common.h"

#define ENABLE_TEST 0

extern void checkBootButtonHold();
extern void setupWiFi();
extern void tryReconnectMqttNonBlocking();
extern void onMqttMessage(char* topic, byte* payload, unsigned int length);
extern void executePullOta();
extern void handleOtaRollbackCheck();
extern void checkOtaVerificationStatus();
extern void publishOtaStatus(const char* state, const char* detail);
extern WiFiClient espClient;
extern PubSubClient mqttClient;
extern volatile bool triggerHttpOta;

const int   MQTT_PORT     = 1883;
const char* MQTT_TOPIC    = "esp/central/sensors";

Preferences preferences;

#if ENABLE_TEST
// Test
void sendSimulatedTelemetry(char* jsonBuffer, size_t bufferSize) {
    static TickType_t lastSimTick = 0;
    static uint32_t fakePacketId = 1;
    TickType_t now = xTaskGetTickCount();

    if ((now - lastSimTick) < pdMS_TO_TICKS(3000)) {
        return;
    }
    lastSimTick = now;

    if (!mqttClient.connected()) {
        return;
    }

    JsonDocument doc;
    doc["sensor_mac"]  = "AA:BB:CC:11:22:33";
    doc["packet_id"]   = fakePacketId++;
    doc["temperature"] = round(random(2400, 3400)) / 100.0;
    doc["humidity"]    = round(random(5500, 8500)) / 100.0;

    size_t len = serializeJson(doc, jsonBuffer, bufferSize);
    if (mqttClient.publish(MQTT_TOPIC, jsonBuffer, len)) {
        Serial.printf("[SIM -> MQTT] %s\n", jsonBuffer);
    }
}
#endif

void gatewayTask(void* pvParameters) {
    espnow_packet_t rxPacket;
    struct_dht20_msg ackMsg = {};
    ackMsg.msgType = MSG_ACK;

    char macStr[18];
    char jsonBuffer[384];

    while (1) {
        handleOtaRollbackCheck();
        checkBootButtonHold();
        if (triggerHttpOta) {
            triggerHttpOta = false;
            executePullOta();
        }
        if (WiFi.status() == WL_CONNECTED) {
            if (!mqttClient.connected()) {
                tryReconnectMqttNonBlocking();
            } else {
                mqttClient.loop();
            }
        }

        if (espnowReceive(&rxPacket, pdMS_TO_TICKS(20))) {
            espnowAddPeer(rxPacket.src_mac);
            ackMsg.packetId = rxPacket.payload.packetId;
            espnowSend(rxPacket.src_mac, ackMsg);

            if (mqttClient.connected()) {
                snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X",
                         rxPacket.src_mac[0], rxPacket.src_mac[1], rxPacket.src_mac[2],
                         rxPacket.src_mac[3], rxPacket.src_mac[4], rxPacket.src_mac[5]);

                JsonDocument doc;
                doc["sensor_mac"]  = macStr;
                doc["packet_id"]   = rxPacket.payload.packetId;
                doc["temperature"] = rxPacket.payload.temperature;
                doc["humidity"]    = rxPacket.payload.humidity;

                size_t len = serializeJson(doc, jsonBuffer, sizeof(jsonBuffer));
                if (mqttClient.publish(MQTT_TOPIC, jsonBuffer, len)) {
                    Serial.printf("[ESP Central -> PC] %s\n", jsonBuffer);
                }
            }
        }

#if ENABLE_TEST
        sendSimulatedTelemetry(jsonBuffer, sizeof(jsonBuffer));
#endif
    }
}

void setup() {
    Serial.begin(BAUDRATE);
    pinMode(BOOT_BTN_PIN, INPUT_PULLUP);
    delay(2000);
    checkOtaVerificationStatus();
    setupWiFi();

    if (!espnowInit(true)) {
        return;
    }

    mqttClient.setServer(savedMqtt.c_str(), MQTT_PORT);
    mqttClient.setCallback(onMqttMessage);
    mqttClient.setBufferSize(512);

    xTaskCreatePinnedToCore(gatewayTask, "Gateway_Task", 8192, nullptr, 2, nullptr, 1);
}

void loop() {
    vTaskDelete(nullptr);
}