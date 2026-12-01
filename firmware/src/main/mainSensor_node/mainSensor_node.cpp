#include <Arduino.h>
#include <FreeRTOS.h>
#include <freertos/task.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <DHT20.h>
#include "common.h"

#define I2C_SDA 11
#define I2C_SCL 12
#define CORE1 1

const char* TARGET_ROUTER_SSID = "Sam-888";
const uint8_t RECEIVER_MAC[]   = {0x10, 0x20, 0xBA, 0x06, 0x55, 0xB0};

DHT20 dht20;
SemaphoreHandle_t serialMutex;
struct_dht20_msg myData;
uint8_t currentChannel = 1;
uint8_t consecutiveFails = 0;
void syncChannelWithRouter() {
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n; i++) {
        if (strcmp(TARGET_ROUTER_SSID, WiFi.SSID(i).c_str()) == 0) {
            uint8_t foundChannel = WiFi.channel(i);
            if (foundChannel != currentChannel) {
                currentChannel = foundChannel;
                esp_wifi_set_promiscuous(true);
                esp_wifi_set_channel(currentChannel, WIFI_SECOND_CHAN_NONE);
                esp_wifi_set_promiscuous(false);

                // Update channel
                esp_now_peer_info_t peerInfo;
                if (esp_now_get_peer(RECEIVER_MAC, &peerInfo) == ESP_OK) {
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
    int status = 0;
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(10000);
    while(1)
    {
        status = dht20.read();
        if(status == DHT20_OK)
        {
            float temperature = dht20.getTemperature();
            float humidity = dht20.getHumidity();
            if (isnan(temperature) || isnan(humidity)) {
                Serial.println("Failed to read from DHT sensor!");
                temperature = humidity =  -1;
            }
            myData.temperature = temperature;
            myData.humidity = humidity;
            if(xSemaphoreTake(serialMutex,portMAX_DELAY)){
                Serial.print("Humidity: ");
                Serial.print(myData.humidity);
                Serial.print(" %");
                Serial.print("===||===");
                Serial.print("Temperature: ");
                Serial.print(myData.temperature);
                Serial.println(" Celsius");
                xSemaphoreGive(serialMutex);
            }
        }
        else
        {
            Serial.println("Failed to read from DHT sensor! - Retrying");
        }
        vTaskDelayUntil(&lastWakeTime, period);
    }
}

void setup() {
    Serial.begin(BAUDRATE);
    Wire.begin(I2C_SDA, I2C_SCL);
    printf("The Address of DHT20: %d\n",dht20.getAddress());
    dht20.begin();
    delay(2000);

    WiFi.mode(WIFI_STA);
    syncChannelWithRouter();

    if (!espnowInit(true)) {
        return;
    }

    if (!espnowAddPeer(RECEIVER_MAC, currentChannel)) {
        Serial.println("Them Peer that bai!");
        return;
    }
    serialMutex = xSemaphoreCreateMutex();
    xTaskCreatePinnedToCore(dht20Func,"Temperature and Humidity",2048,nullptr,2,nullptr,CORE1);

}

void loop() {
    if (espnowSendWithAck(RECEIVER_MAC, myData, 300)) {
        consecutiveFails = 0;
        Serial.printf("Gui goi #%lu thanh cong (kenh %d)\n", myData.packetId, currentChannel);
        Serial.printf("[Sensor Node -> Esp Central] [Message Type: %d Package ID: %d Temperature: %.2f Humidity: %.2f]\n",\
        myData.msgType,myData.packetId,myData.temperature,myData.humidity);
    } else {
        consecutiveFails++;
        Serial.printf("Mat ACK lan %d...\n", consecutiveFails);
        // Loss three continuous ACK => Scan the channel of Router
        if (consecutiveFails >= 3) {
            Serial.println("Dang quet lai kenh song cua Central...");
            syncChannelWithRouter();
            consecutiveFails = 0;
        }
    }

    delay(2000);
}