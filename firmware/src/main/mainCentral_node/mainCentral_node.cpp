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
#include "../../../include/centralNode/tinyml_engine.h"
TinyMlEngine aiEngine;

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

WiFiClient coreIotWifiClient;
PubSubClient coreIotClient(coreIotWifiClient);

const int   MQTT_PORT     = 1883;
const char* MQTT_TOPIC    = "esp/central/sensors";
const char* COREIOT_HOST  = "app.coreiot.io";
const int   COREIOT_PORT  = 1883;
const char* COREIOT_TOKEN = "uj8vx5jhfidd61imm3k8";
uint8_t sensorNodeMac[6] = {0x80, 0xB5, 0x4E, 0xDE, 0xEE, 0xB8};
bool hasLearnedNodeMac = false;

Preferences preferences;

bool currentPumpState = false;
bool currentFanState  = false;
volatile bool pendingNodeControl = false;

void dispatchControlToSensorNode(bool pump, bool fan) {
    uint8_t ch = WiFi.channel();
    espnowAddPeer(sensorNodeMac, ch, false);

    struct_dht20_msg cmdPacket = {};
    cmdPacket.msgType      = MSG_CONTROL;
    cmdPacket.packetId     = millis();
    cmdPacket.pumpState    = pump;
    cmdPacket.fanState     = fan;

    // Dùng espnowSendWithAck hoặc espnowSend tùy theo cách Sensor Node phản hồi ACK
    if (espnowSend(sensorNodeMac, cmdPacket)) {
        Serial.printf("[Central -> Sensor Node] Gui lenh Pump: %s | Fan: %s (Kenh %d)\n",
                      pump ? "ON" : "OFF", fan ? "ON" : "OFF", ch);
    } else {
        Serial.println("[Central -> Sensor Node] Loi gui lenh ESP-NOW!");
    }
}

void onCoreIotMessage(char* topic, byte* payload, unsigned int length) {
    String topicStr = String(topic);

    if (topicStr.startsWith("v1/devices/me/rpc/request/")) {
        String requestId = topicStr.substring(strlen("v1/devices/me/rpc/request/"));
        String responseTopic = "v1/devices/me/rpc/response/" + requestId;

        JsonDocument doc;
        if (deserializeJson(doc, payload, length)) {
            return;
        }

        const char* method = doc["method"];
        bool targetState   = doc["params"] | false;

        if (method && strcmp(method, "setPump") == 0) {
            currentPumpState = targetState;
            pendingNodeControl = true;

            JsonDocument resDoc;
            resDoc["pump_state"] = currentPumpState;
            char resBuf[64];
            serializeJson(resDoc, resBuf);
            coreIotClient.publish(responseTopic.c_str(), resBuf);
        }
        else if (method && strcmp(method, "setFan") == 0) {
            currentFanState = targetState;
            pendingNodeControl = true;

            JsonDocument resDoc;
            resDoc["fan_state"] = currentFanState;
            char resBuf[64];
            serializeJson(resDoc, resBuf);
            coreIotClient.publish(responseTopic.c_str(), resBuf);
        }
    }
}

// void tryReconnectCoreIotNonBlocking() {
//     static TickType_t lastAttempt = 0;
//     TickType_t now = xTaskGetTickCount();
//     if ((now - lastAttempt) < pdMS_TO_TICKS(5000)) {
//         return;
//     }
//     lastAttempt = now;

//     if (coreIotClient.connect("ESP32_Central_CoreIOT", COREIOT_TOKEN, NULL)) {
//         Serial.println("[CoreIOT] Da ket noi Cloud MQTT!");
//         coreIotClient.subscribe("v1/devices/me/rpc/request/+");
//     }
// }

#if ENABLE_TEST
void sendSimulatedTelemetry(char* jsonBuffer, size_t bufferSize) {
    static TickType_t lastSimTick = 0;
    static uint32_t fakePacketId = 1;
    static int step = 0;
    TickType_t now = xTaskGetTickCount();

    if ((now - lastSimTick) < pdMS_TO_TICKS(5000)) return;
    lastSimTick = now;
    if (!mqttClient.connected()) return;

    // Kịch bản 3 giai đoạn: Bình thường -> Khô đất -> Khô nóng
    float simT[] = {27.0f, 29.0f, 38.0f};
    float simH[] = {68.0f, 52.0f, 35.0f};
    float simS[] = {60.0f, 28.0f, 18.0f};

    float t = simT[step % 3];
    float h = simH[step % 3];
    float s = simS[step % 3];
    step++;

    AiInferenceResult aiRes = aiEngine.predict(t, h, s);

    JsonDocument doc;
    doc["sensor_mac"]    = "AA:BB:CC:11:22:33";
    doc["packet_id"]     = fakePacketId++;
    doc["temperature"]   = t;
    doc["humidity"]      = h;
    doc["soil_moisture"] = s;
    doc["pump_state"]    = currentPumpState;
    doc["fan_state"]     = currentFanState;
    doc["ai_state_code"] = aiRes.stateCode;
    doc["ai_state"]      = aiRes.stateText;
    doc["ai_confidence"] = aiRes.confidence;

    size_t len = serializeJson(doc, jsonBuffer, bufferSize);
    if (mqttClient.publish(MQTT_TOPIC, jsonBuffer, len)) {
        Serial.printf("[SIM + AI -> PC] %s\n", jsonBuffer);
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
            // if (!coreIotClient.connected()) {
            //     tryReconnectCoreIotNonBlocking();
            // } else {
            //     coreIotClient.loop();
            // }
        }
        if (pendingNodeControl) {
            pendingNodeControl = false;
            dispatchControlToSensorNode(currentPumpState, currentFanState);
        }
        if (espnowReceive(&rxPacket, pdMS_TO_TICKS(20))) {
            memcpy(sensorNodeMac, rxPacket.src_mac, 6);
            hasLearnedNodeMac = true;

            espnowAddPeer(rxPacket.src_mac);
            ackMsg.packetId = rxPacket.payload.packetId;
            espnowSend(rxPacket.src_mac, ackMsg);

            currentPumpState = rxPacket.payload.pumpState;
            currentFanState  = rxPacket.payload.fanState;
            AiInferenceResult aiRes = aiEngine.predict(
                rxPacket.payload.temperature,
                rxPacket.payload.humidity,
                rxPacket.payload.soilMoisture
            );
            if (mqttClient.connected()) {
                snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X",
                         rxPacket.src_mac[0], rxPacket.src_mac[1], rxPacket.src_mac[2],
                         rxPacket.src_mac[3], rxPacket.src_mac[4], rxPacket.src_mac[5]);

                JsonDocument doc;
                doc["sensor_mac"]  = macStr;
                doc["packet_id"]   = rxPacket.payload.packetId;
                doc["temperature"] = rxPacket.payload.temperature;
                doc["humidity"]    = rxPacket.payload.humidity;
                doc["soil_moisture"] = rxPacket.payload.soilMoisture;
                doc["pump_state"]    = rxPacket.payload.pumpState;
                doc["fan_state"]     = rxPacket.payload.fanState;

                doc["ai_state_code"] = aiRes.stateCode;
                doc["ai_state"]      = aiRes.stateText;
                doc["ai_confidence"] = aiRes.confidence;

                size_t len = serializeJson(doc, jsonBuffer, sizeof(jsonBuffer));
                if (mqttClient.publish(MQTT_TOPIC, jsonBuffer, len)) {
                    Serial.printf("[ESP Central -> PC] %s\n", jsonBuffer);
                }
            }
            // if (coreIotClient.connected()) {
            //     JsonDocument coreDoc;
            //     coreDoc["temperature"]   = rxPacket.payload.temperature;
            //     coreDoc["humidity"]      = rxPacket.payload.humidity;
            //     coreDoc["soil_moisture"] = rxPacket.payload.soilMoisture;
            //     coreDoc["pump_state"]    = rxPacket.payload.pumpState;
            //     coreDoc["fan_state"]     = rxPacket.payload.fanState;

            //     char coreBuf[256];
            //     size_t coreLen = serializeJson(coreDoc, coreBuf, sizeof(coreBuf));
            //     if (coreIotClient.publish("esp/telemetry", coreBuf, coreLen)) {
            //         Serial.printf("[ESP Central -> CoreIOT] %s\n", coreBuf);
            //     }
            // }
        }

#if ENABLE_TEST
        sendSimulatedTelemetry(jsonBuffer, sizeof(jsonBuffer));
#endif
    }
}

void setup() {
    Serial.begin(BAUDRATE);
    pinMode(BOOT_BTN_PIN, INPUT_PULLUP);
    aiEngine.begin();
    delay(2000);
    checkOtaVerificationStatus();
    setupWiFi();

    if (!espnowInit(true)) {
        return;
    }
    mqttClient.setServer(savedMqtt.c_str(), MQTT_PORT);
    mqttClient.setCallback(onMqttMessage);
    mqttClient.setBufferSize(512);

    // coreIotClient.setServer(COREIOT_HOST, COREIOT_PORT);
    // coreIotClient.setCallback(onCoreIotMessage);
    // coreIotClient.setBufferSize(512);

    xTaskCreatePinnedToCore(gatewayTask, "Gateway_Task", 8192, nullptr, 2, nullptr, 1);
}

void loop() {
    vTaskDelete(nullptr);
}