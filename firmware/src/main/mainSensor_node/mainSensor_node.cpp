#include <Arduino.h>
#include <FreeRTOS.h>
#include <freertos/task.h>
#include <WebServer.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <DHT20.h>
#include <Adafruit_NeoPixel.h>
#include "common.h"
#include "../../../webpage/webPage_SensorNode.h"

#define I2C_SDA 11
#define I2C_SCL 12
#define CORE1 1

// ---------------- Cảm biến độ ẩm đất ----------------
#define SOIL_ADC_PIN   9      // ESP32-S3 GPIO9 (ADC1_CH8) - dùng được khi bật WiFi/ESP-NOW
// Cảm biến loại điện trở (2 que + module LM393): khô / ngoài không khí -> ADC = 4095 là BÌNH THƯỜNG
#define SOIL_DRY_RAW   4095   // Hiệu chuẩn: giá trị ADC khi đất khô hoàn toàn
#define SOIL_WET_RAW   1200   // Hiệu chuẩn: giá trị ADC khi nhúng que vào nước
#define SOIL_RAW_MIN   100    // Dưới mức này -> coi như AO chạm GND / mất nguồn cảm biến
#define SOIL_SAMPLES   16     // Số mẫu lấy trung bình để giảm nhiễu ADC
#define SOIL_DEBUG_RAW 1      // 1 = in giá trị ADC thô để hiệu chuẩn, xong thì đặt 0

// ---------------- Actuator ----------------
// TẠM THỜI: dùng 2 LED có sẵn trên Yolo UNO thay cho rơ-le
//   Pump -> LED đơn GPIO48
//   Fan  -> LED RGB NeoPixel GPIO45 (sáng màu xanh dương)
// Khi lắp rơ-le thật: đặt USE_ONBOARD_LED_ACTUATORS = 0
#define USE_ONBOARD_LED_ACTUATORS 1
#define PUMP_LED_PIN   48
#define FAN_RGB_PIN    45
#define PUMP_RELAY_PIN 16     // Chân GPIO điều khiển Rơ-le Bơm (Pump)
#define FAN_RELAY_PIN  17     // Chân GPIO điều khiển Rơ-le Quạt (Fan)
#define RELAY_ACTIVE_LOW false // Đổi thành true nếu dùng module rơ-le kích mức thấp (LOW = Bật)

#if USE_ONBOARD_LED_ACTUATORS
Adafruit_NeoPixel fanRgb(1, FAN_RGB_PIN, NEO_GRB + NEO_KHZ800);
#endif
const char* TARGET_ROUTER_SSID = "Sam-888";
const uint8_t RECEIVER_MAC[]   = {0x10, 0x20, 0xBA, 0x06, 0x55, 0xB0};

String targetRouterSsid = "Sam-888";
uint8_t receiverMac[6]  = {0x10, 0x20, 0xBA, 0x06, 0x55, 0xB0};
constexpr unsigned long MAX_PUMP_RUNTIME_MS = 120000;

Preferences preferences;
WebServer configServer(80);
bool isConfigPortalMode = false;

DHT20 dht20;
SemaphoreHandle_t serialMutex;
SemaphoreHandle_t dataMutex;
struct_dht20_msg myData;
uint8_t currentChannel = 1;
uint8_t consecutiveFails = 0;
volatile bool commandReceivedFlag = false;
unsigned long pumpStartTime = 0;

// ================= TIỆN ÍCH CHUYỂN ĐỔI CHUỖI MAC <-> MẢNG BYTE =================
String macToString(const uint8_t* mac) {
    char buf[18];
    snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return String(buf);
}

bool parseMacString(const String& macStr, uint8_t* outMac) {
    int values[6];
    if (sscanf(macStr.c_str(), "%x:%x:%x:%x:%x:%x",
               &values[0], &values[1], &values[2],
               &values[3], &values[4], &values[5]) == 6) {
        for (int i = 0; i < 6; i++) {
            outMac[i] = (uint8_t)values[i];
        }
        return true;
    }
    return false;
}

// ================= ĐỌC & LƯU CẤU HÌNH TRONG BỘ NHỚ FLASH (NVS) =================
void loadNodeConfig() {
    preferences.begin("node_cfg", true);
    targetRouterSsid = preferences.getString("ssid", "Sam-888");
    String savedMacStr = preferences.getString("mac", "10:20:BA:06:55:B0");
    preferences.end();

    parseMacString(savedMacStr, receiverMac);
    Serial.printf("[Config] Loaded SSID: %s | Receiver MAC: %s\n",
                  targetRouterSsid.c_str(), macToString(receiverMac).c_str());
}

void saveNodeConfig(const String& ssid, const String& macStr) {
    preferences.begin("node_cfg", false);
    preferences.putString("ssid", ssid);
    preferences.putString("mac", macStr);
    preferences.end();
}

// ================= CHẾ ĐỘ WEB SERVER CẤU HÌNH (AP MODE: 192.168.4.1) =================
void startConfigPortal() {
    isConfigPortalMode = true;
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP);
    WiFi.softAP("ESP32-SensorNode-Setup");

    Serial.println("\n==========================================");
    Serial.println("[AP MODE] Mo Web Server cau hinh Sensor Node");
    Serial.println("[AP MODE] Wi-Fi: ESP32-SensorNode-Setup");
    Serial.print("[AP MODE] Truy cap: http://");
    Serial.println(WiFi.softAPIP());
    Serial.println("==========================================\n");

    configServer.on("/", HTTP_GET, []() {
        String html = FPSTR(NODE_CONFIG_HTML);
        html.replace("%NODE_MAC%", WiFi.macAddress());
        html.replace("%SAVED_SSID%", targetRouterSsid);
        html.replace("%SAVED_MAC%", macToString(receiverMac));
        configServer.send(200, "text/html", html);
    });

    configServer.on("/save", HTTP_POST, []() {
        if (configServer.hasArg("ssid") && configServer.hasArg("mac")) {
            String newSsid = configServer.arg("ssid");
            String newMac  = configServer.arg("mac");
            newSsid.trim();
            newMac.trim();
            newMac.toUpperCase();

            uint8_t testMac[6];
            if (!parseMacString(newMac, testMac)) {
                configServer.send(400, "text/plain; charset=utf-8", "Loi: Dinh dang dia chi MAC khong hop le!");
                return;
            }

            saveNodeConfig(newSsid, newMac);
            configServer.send(200, "text/html; charset=utf-8",
                              "<body style='background:#070b14;color:#10b981;font-family:sans-serif;text-align:center;padding-top:60px;'>"
                              "<h2>Da luu cau hinh thanh cong!</h2><p>ESP32 Sensor Node dang khoi dong lai...</p></body>");
            delay(1500);
            ESP.restart();
        } else {
            configServer.send(400, "text/plain", "Thieu tham so cau hinh!");
        }
    });

    configServer.begin();
}

// Kiểm tra nhấn giữ nút BOOT 3 giây để vào chế độ Web cấu hình
void checkBootButtonConfigMode() {
    static unsigned long pressStart = 0;
    if (digitalRead(BOOT_BTN_PIN) == LOW) {
        if (pressStart == 0) pressStart = millis();
        if (millis() - pressStart >= 3000) {
            Serial.println("[BTN] Nhan giu BOOT 3s -> Chuyen sang Web Config Portal!");
            startConfigPortal();
        }
    } else {
        pressStart = 0;
    }
}

void applyActuatorOutputs(bool pump, bool fan);

void initActuators() {
#if USE_ONBOARD_LED_ACTUATORS
    pinMode(PUMP_LED_PIN, OUTPUT);
    fanRgb.begin();
    fanRgb.setBrightness(40);
#else
    pinMode(PUMP_RELAY_PIN, OUTPUT);
    pinMode(FAN_RELAY_PIN, OUTPUT);
#endif
    applyActuatorOutputs(false, false);
}

void applyActuatorOutputs(bool pump, bool fan) {
#if USE_ONBOARD_LED_ACTUATORS
    digitalWrite(PUMP_LED_PIN, pump ? HIGH : LOW);
    fanRgb.setPixelColor(0, fan ? fanRgb.Color(0, 0, 255) : 0);
    fanRgb.show();
#else
    const uint8_t on  = RELAY_ACTIVE_LOW ? LOW  : HIGH;
    const uint8_t off = RELAY_ACTIVE_LOW ? HIGH : LOW;
    digitalWrite(PUMP_RELAY_PIN, pump ? on : off);
    digitalWrite(FAN_RELAY_PIN,  fan  ? on : off);
#endif
}

// Đọc độ ẩm đất: trả về 0..100 (%), hoặc -1 nếu cảm biến lỗi / bị rút ra
float readSoilPercent() {
    uint32_t sum = 0;
    for (int i = 0; i < SOIL_SAMPLES; i++) {
        sum += analogRead(SOIL_ADC_PIN);
        delayMicroseconds(200);
    }
    int raw = sum / SOIL_SAMPLES;

    // Khô (raw cao) -> 0%, Ướt (raw thấp) -> 100%
    float pct = (float)(SOIL_DRY_RAW - raw) * 100.0f / (SOIL_DRY_RAW - SOIL_WET_RAW);
    pct = constrain(pct, 0.0f, 100.0f);

#if SOIL_DEBUG_RAW
    Serial.printf("[Soil] ADC raw = %d -> %.1f %%\n", raw, pct);
#endif

    if (raw < SOIL_RAW_MIN) {
        Serial.printf("[Soil] ADC qua thap (%d) -> AO cham GND / mat nguon cam bien!\n", raw);
        return -1;
    }
    return pct;
}

void syncChannelWithRouter() {
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n; i++) {
        if (strcmp(targetRouterSsid.c_str(), WiFi.SSID(i).c_str()) == 0) {
            uint8_t foundChannel = WiFi.channel(i);
            if (foundChannel != currentChannel) {
                currentChannel = foundChannel;
                esp_wifi_set_promiscuous(true);
                esp_wifi_set_channel(currentChannel, WIFI_SECOND_CHAN_NONE);
                esp_wifi_set_promiscuous(false);

                // Update channel
                esp_now_peer_info_t peerInfo;
                if (esp_now_get_peer(receiverMac, &peerInfo) == ESP_OK) {
                    peerInfo.channel = currentChannel;
                    esp_now_mod_peer(&peerInfo);
                }
                Serial.printf("[ESP-NOW] Updated new Channel: %d\n", currentChannel);
            }
            break;
        }
    }
    // Release the memory
    WiFi.scanDelete();
}

void dht20Func(void* pvParameters)
{
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(10000);
    while(1)
    {
        // DHT20 (nhiệt độ / độ ẩm không khí)
        float temperature = NAN;
        float humidity    = NAN;
        if (dht20.read() == DHT20_OK) {
            temperature = dht20.getTemperature();
            humidity    = dht20.getHumidity();
            if (isnan(temperature) || isnan(humidity)) {
                Serial.println("Failed to read from DHT sensor!");
            }
        } else {
            Serial.println("Failed to read from DHT sensor! - Retrying");
        }

        // Độ ẩm đất: đọc ĐỘC LẬP với DHT20 (DHT20 lỗi vẫn cập nhật được soil)
        float soilPercent = readSoilPercent();

        if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
            if (!isnan(temperature) && !isnan(humidity)) {
                myData.temperature = temperature;
                myData.humidity    = humidity;
            }
            myData.soilMoisture = soilPercent;   // -1 = cảm biến đất lỗi
            xSemaphoreGive(dataMutex);
        }

        vTaskDelayUntil(&lastWakeTime, period);
    }
}

void checkPumpFailSafe() {
    bool triggered = false;
    if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(50))) {
        if (myData.pumpState && (millis() - pumpStartTime >= MAX_PUMP_RUNTIME_MS)) {
            myData.pumpState = false;
            pumpStartTime = 0;
            applyActuatorOutputs(false, myData.fanState);
            triggered = true;
        }
        xSemaphoreGive(dataMutex);
    }

    if (triggered) {
        if (xSemaphoreTake(serialMutex, pdMS_TO_TICKS(50))) {
            Serial.println("[FAIL-SAFE] CANH BAO: Bom chay qua 120! Tu dong ngat an toan.");
            xSemaphoreGive(serialMutex);
        }
        commandReceivedFlag = true; // Gửi ngay trạng thái đã tắt bơm về Central
    }
}
void processIncomingCommands() {
    espnow_packet_t rxPacket;
    
    // Lấy gói tin từ rxQueue (không chặn vòng lặp: ticksToWait = 0)
    while (espnowReceive(&rxPacket, 0)) {
        // 1. Kiểm tra đúng địa chỉ MAC của ESP32 Central
        if (memcmp(rxPacket.src_mac, receiverMac, 6) != 0) {
            continue;
        }

        // 2. Xử lý gói tin điều khiển Pump / Fan
        if (rxPacket.payload.msgType == MSG_CONTROL) {
            // Gửi ngay gói ACK xác nhận về cho ESP32 Central (nếu Central dùng espnowSendWithAck)
            struct_dht20_msg ackMsg = rxPacket.payload;
            ackMsg.msgType = MSG_ACK;
            espnowSend(receiverMac, ackMsg);

            if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(100))) {
                if (rxPacket.payload.pumpState && !myData.pumpState) {
                    pumpStartTime = millis();
                } else if (!rxPacket.payload.pumpState) {
                    pumpStartTime = 0;
                }

                myData.pumpState = rxPacket.payload.pumpState;
                myData.fanState  = rxPacket.payload.fanState;
                xSemaphoreGive(dataMutex);
            }

            // Thực thi đóng/ngắt phần cứng ngay lập tức
            applyActuatorOutputs(rxPacket.payload.pumpState, rxPacket.payload.fanState);
            commandReceivedFlag = true; // Kích hoạt gửi telemetry cập nhật trạng thái lên CoreIOT
        }
    }
}

void setup() {
    Serial.begin(BAUDRATE);

    // Tạo mutex ĐẦU TIÊN: loop()/checkPumpFailSafe() dùng chúng kể cả khi setup() return sớm
    serialMutex = xSemaphoreCreateMutex();
    dataMutex = xSemaphoreCreateMutex();

    Wire.begin(I2C_SDA, I2C_SCL);
    printf("The Address of DHT20: %d\n",dht20.getAddress());
    dht20.begin();

    pinMode(BOOT_BTN_PIN, INPUT_PULLUP);
    analogReadResolution(12);
    analogSetPinAttenuation(SOIL_ADC_PIN, ADC_11db);   // đo được 0..~3.1V
    initActuators();
    loadNodeConfig();
    if (digitalRead(BOOT_BTN_PIN) == LOW) {
        startConfigPortal();
        return;
    }
    delay(2000);

    WiFi.mode(WIFI_STA);
    syncChannelWithRouter();

    if (!espnowInit(true)) {
        return;
    }

    if (!espnowAddPeer(receiverMac, currentChannel)) {
        Serial.println("Them Peer that bai!");
        return;
    }
    myData.msgType = MSG_DATA;
    myData.packetId = 0;
    myData.temperature = 0;
    myData.humidity = 0;
    myData.soilMoisture = 0;
    myData.pumpState = false;
    myData.fanState = false;
    processIncomingCommands();   // sau khi đã khởi tạo myData, để lệnh nhận được không bị ghi đè
    xTaskCreatePinnedToCore(dht20Func,"Temperature and Humidity",3072,nullptr,2,nullptr,CORE1);

}

void loop() {
    if (isConfigPortalMode) {
        configServer.handleClient();
        delay(5);
        return;
    }
    checkBootButtonConfigMode();
    checkPumpFailSafe();
    processIncomingCommands();
    if (commandReceivedFlag) {
        commandReceivedFlag = false;
        struct_dht20_msg ackPacket;
        if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(100))) {
            myData.msgType = MSG_TYPE_TELEMETRY;
            myData.packetId++;
            ackPacket = myData;
            xSemaphoreGive(dataMutex);
        }

        if (espnowSendWithAck(receiverMac, ackPacket, 300)) {
            if (xSemaphoreTake(serialMutex, pdMS_TO_TICKS(50))) {
                Serial.printf("[ACK -> Central] Da xac nhan trang thai Pump: %s | Fan: %s\n",
                              ackPacket.pumpState ? "ON" : "OFF", ackPacket.fanState ? "ON" : "OFF");
                xSemaphoreGive(serialMutex);
            }
        }
    }
    static unsigned long lastSendTime = 0;
    if (millis() - lastSendTime >= 2500) {
        lastSendTime = millis();

        struct_dht20_msg txPacket;
        if (xSemaphoreTake(dataMutex, pdMS_TO_TICKS(100))) {
            myData.msgType = MSG_TYPE_TELEMETRY;
            myData.packetId++;
            txPacket = myData;
            xSemaphoreGive(dataMutex);
        }

        if (espnowSendWithAck(receiverMac, txPacket, 300)) {
            consecutiveFails = 0;
            if (xSemaphoreTake(serialMutex, pdMS_TO_TICKS(50))) {
                Serial.printf("[Sensor Node -> Central] # %lu | T: %.2f | H: %.2f | Soil: %.1f | Pump: %d | Fan: %d\n",
                              txPacket.packetId, txPacket.temperature, txPacket.humidity,
                              txPacket.soilMoisture, txPacket.pumpState, txPacket.fanState);
                xSemaphoreGive(serialMutex);
            }
        } else {
            consecutiveFails++;
            Serial.printf("[ESP-NOW] Mat ACK lan %d...\n", consecutiveFails);
            if (consecutiveFails >= 3) {
                Serial.println("[ESP-NOW] Dang quet lai kenh song cua Central...");
                syncChannelWithRouter();
                consecutiveFails = 0;
            }
        }
    }

    delay(20);
}