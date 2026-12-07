#include <Arduino.h>
#include <ArduinoJson.h>
#include <esp_wifi.h>
#include <PubSubClient.h>
#include <Preferences.h>
#include <HTTPClient.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include <esp_partition.h>

#define FIRMWARE_VERSION "1.0.3"

extern Preferences preferences;
extern String savedMqtt;
extern bool currentPumpState;
extern bool currentFanState;
extern volatile bool pendingNodeControl;

const int OTA_SERVER_PORT = 8000;
const char* MQTT_STATUS_TOPIC = "esp/central/ota_status";
const char* MQTT_TOPIC_SUB    = "esp/central/control";
bool isPendingVerify = false;
unsigned long bootStartTime = 0;
volatile bool triggerHttpOta = false;
const unsigned long OTA_VERIFY_TIMEOUT_MS = 30000;
const char* MQTT_CMD_TOPIC      = "esp/central/cmd";

WiFiClient espClient;
PubSubClient mqttClient(espClient);

void publishOtaStatus(const char* state, const char* detail) {
    if (!mqttClient.connected()) return;

    JsonDocument doc;
    doc["version"] = FIRMWARE_VERSION;
    doc["state"]   = state;   // "DOWNLOADING", "FLASHED", "VERIFIED", "ROLLBACK", "ERROR"
    doc["detail"]  = detail;

    char buf[256];
    size_t len = serializeJson(doc, buf, sizeof(buf));
    mqttClient.publish(MQTT_STATUS_TOPIC, buf, len);
    mqttClient.loop();
}

void checkOtaVerificationStatus() {
    const esp_partition_t* running = esp_ota_get_running_partition();
    esp_ota_img_states_t ota_state;

    // Open memory with namespace is "wifi-cfg: to get the value of "ota_pending"
    preferences.begin("wifi-cfg", true);
    bool nvsPending = preferences.getBool("ota_pending", false);
    preferences.end();

    bool idfPending = (esp_ota_get_state_partition(running, &ota_state) == ESP_OK &&
                       ota_state == ESP_OTA_IMG_PENDING_VERIFY);

    if (idfPending || nvsPending) {
        isPendingVerify = true;
        bootStartTime = millis();
        Serial.printf("[OTA-Verify] Partition '%s' (v%s) is verifying in 30s...\n",
                      running->label, FIRMWARE_VERSION);
    } else {
        Serial.printf("[OTA-Verify] Running on '%s' (v%s)\n",
                      running->label, FIRMWARE_VERSION);
    }
}

void handleOtaRollbackCheck() {
    if (!isPendingVerify) return;
    if (WiFi.status() == WL_CONNECTED && mqttClient.connected()) {
        esp_ota_mark_app_valid_cancel_rollback();

        preferences.begin("wifi-cfg", false);
        preferences.putBool("ota_pending", false);
        preferences.end();

        isPendingVerify = false;
        Serial.println("[OTA-Verify] Successful! The new firmware is acceptable.");
        publishOtaStatus("VERIFIED", "New Firmware is running good!");
        return;
    }

    if ((millis() - bootStartTime) > OTA_VERIFY_TIMEOUT_MS) {
        Serial.println("[OTA-Verify] Error: Exceed 30s for connecting to MQTT Broker -> Rollback...");

        preferences.begin("wifi-cfg", false);
        preferences.putBool("ota_pending", false);
        preferences.putBool("did_rollback", true);
        preferences.end();

        const esp_partition_t* prevPartition = esp_ota_get_next_update_partition(nullptr);
        if (prevPartition != nullptr) {
            Serial.printf("[OTA-Verify] Move boot pointer point to previous partition '%s'...\n", prevPartition->label);
            esp_ota_set_boot_partition(prevPartition);
        }
        delay(500);
        esp_restart();
    }
}

void executePullOta() {
    String baseUrl = "http://" + savedMqtt + ":" + String(OTA_SERVER_PORT);
    HTTPClient http;
    Serial.printf("[HTTP-OTA] Checking current version %s/version...\n", baseUrl.c_str());
    http.begin(baseUrl + "/version");
    http.setTimeout(8000);
    int code = http.GET();

    if (code != HTTP_CODE_OK) {
        Serial.printf("[HTTP-OTA] Cannot connect to OTA Server (HTTP %d)\n", code);
        http.end();
        return;
    }

    JsonDocument metaDoc;
    DeserializationError jsonErr = deserializeJson(metaDoc, http.getString());
    http.end();

    if (jsonErr) {
        Serial.println("[HTTP-OTA] Loi doc JSON tu /version");
        return;
    }

    String serverVer = metaDoc["version"].as<String>();
    int expectedSize = metaDoc["size"].as<int>();
    String expectedSha = metaDoc["sha256"].as<String>();

    if (serverVer == FIRMWARE_VERSION) {
        Serial.printf("[HTTP-OTA] Thiet bi da o phien ban moi nhat (%s). Bo qua.\n", serverVer.c_str());
        return;
    }

    Serial.printf("[HTTP-OTA] Phat hien ban moi: %s -> %s (%d bytes)\n",
                  FIRMWARE_VERSION, serverVer.c_str(), expectedSize);

    const esp_partition_t* updatePartition = esp_ota_get_next_update_partition(nullptr);
    if (!updatePartition) {
        Serial.println("[HTTP-OTA] Loi: Khong tim thay phan vung OTA!");
        return;
    }

    esp_ota_handle_t otaHandle = 0;
    if (esp_ota_begin(updatePartition, expectedSize, &otaHandle) != ESP_OK) {
        Serial.println("[HTTP-OTA] Loi esp_ota_begin!");
        return;
    }
    publishOtaStatus("DOWNLOADING", ("Dang tai ban v" + serverVer + " (" + String(expectedSize) + " bytes)").c_str());
    http.begin(baseUrl + "/firmware.bin");
    http.setTimeout(15000);
    if (http.GET() != HTTP_CODE_OK) {
        Serial.println("[HTTP-OTA] Loi tai file firmware.bin!");
        publishOtaStatus("ERROR", "Loi tai file hoac sai ma SHA-256, da huy OTA!");
        esp_ota_abort(otaHandle);
        http.end();
        return;
    }

    mbedtls_sha256_context shaCtx;
    mbedtls_sha256_init(&shaCtx);
    mbedtls_sha256_starts(&shaCtx, 0);

    WiFiClient* stream = http.getStreamPtr();
    uint8_t buff[1024];
    int totalWritten = 0;

    while (http.connected() && totalWritten < expectedSize) {
        size_t avail = stream->available();
        if (avail > 0) {
            int bytesRead = stream->readBytes(buff, min(avail, sizeof(buff)));
            if (bytesRead > 0) {
                if (esp_ota_write(otaHandle, buff, bytesRead) != ESP_OK) {
                    Serial.println("[HTTP-OTA] Loi ghi Flash!");
                    esp_ota_abort(otaHandle);
                    mbedtls_sha256_free(&shaCtx);
                    http.end();
                    return;
                }
                mbedtls_sha256_update(&shaCtx, buff, bytesRead);
                totalWritten += bytesRead;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    http.end();

    uint8_t hashOutput[32];
    mbedtls_sha256_finish(&shaCtx, hashOutput);
    mbedtls_sha256_free(&shaCtx);

    char actualSha[65];
    for (int i = 0; i < 32; i++) {
        sprintf(actualSha + (i * 2), "%02x", hashOutput[i]);
    }
    actualSha[64] = '\0';

    if (totalWritten != expectedSize || expectedSha != String(actualSha)) {
        Serial.printf("[HTTP-OTA] LOI TOAN VEN! Size: %d/%d | SHA khong khop!\n", totalWritten, expectedSize);
        esp_ota_abort(otaHandle);
        return;
    }

    if (esp_ota_end(otaHandle) == ESP_OK && esp_ota_set_boot_partition(updatePartition) == ESP_OK) {
        Serial.println("[HTTP-OTA] Xac thuc SHA-256 thanh cong! Dang khoi dong lai...");
        preferences.begin("wifi-cfg", false);
        preferences.putBool("ota_pending", true);
        preferences.end();
        publishOtaStatus("FLASHED", ("Da ghi xong v" + serverVer + ", dang khoi dong lai...").c_str());
        delay(1000);
        esp_restart();
    } else {
        publishOtaStatus("ERROR", "Loi tai file hoac sai ma SHA-256, da huy OTA!");
        Serial.println("[HTTP-OTA] Loi xac thuc cau truc anh firmware!");
    }
}

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
    String msg = "";
    for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
    msg.trim();

    if (strcmp(topic, MQTT_CMD_TOPIC) == 0 && msg == "OTA_UPDATE") {
        triggerHttpOta = true;
        return;
    }

    // if (strcmp(topic, MQTT_TOPIC_SUB) == 0) {
    //     Serial.printf("[Local MQTT -> Central] %s: %s\n", topic, msg.c_str());
    //     JsonDocument doc;
    //     DeserializationError err = deserializeJson(doc, payload, length);
    //     if (err) {
    //         Serial.printf("[Local MQTT] Loi parse JSON: %s\n", err.c_str());
    //         return;
    //     }

    //     if (doc["pump"].is<bool>()) {
    //         currentPumpState = doc["pump"].as<bool>();
    //         pendingNodeControl = true;
    //     }
    //     if (doc["fan"].is<bool>()) {
    //         currentFanState = doc["fan"].as<bool>();
    //         pendingNodeControl = true;
    //     }
    // }
}
void tryReconnectMqttNonBlocking() {
    static TickType_t lastAttemptTick = 0;
    TickType_t now = xTaskGetTickCount();

    if ((now - lastAttemptTick) < pdMS_TO_TICKS(3000)) {
        return;
    }
    lastAttemptTick = now;

    String clientId = "ESP32_Central_" + String((uint32_t)ESP.getEfuseMac(), HEX);
    if (mqttClient.connect(clientId.c_str())) {
        Serial.println("[MQTT] Connected to MQTT Broker!");
        mqttClient.subscribe(MQTT_CMD_TOPIC);
        //mqttClient.subscribe(MQTT_TOPIC_SUB);
        preferences.begin("wifi-cfg", false);
        bool didRollback = preferences.getBool("did_rollback", false);
        if (didRollback) {
            preferences.putBool("did_rollback", false);
            preferences.end();
            publishOtaStatus("ROLLBACK", "Canh bao: Ban cap nhat truoc bi loi mang/MQTT, da tu dong Rollback ve ban cu!");
        } else {
            preferences.end();
            publishOtaStatus("ONLINE", "Thiet bi dang hoat dong binh thuong.");
        }
    } else {
        Serial.printf("[MQTT] Disconnected to MQTT Broker with error code (rc=%d), keep receiving ESP-NOW...\n", mqttClient.state());
        Serial.printf("PC IP: %s\n", savedMqtt);
    }
}