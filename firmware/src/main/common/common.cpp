#include "common.h"
#include <WiFi.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

static QueueHandle_t rxQueue = nullptr;
static QueueHandle_t ackQueue = nullptr;
static uint32_t currentPacketId = 0;

static void internalOnDataRecv(const uint8_t* mac, const uint8_t* incomingData, int len) {
    if (len != sizeof(struct_dht20_msg)) {
        return;
    }

    espnow_packet_t packet;
    memcpy(packet.src_mac, mac, 6);
    memcpy(&packet.payload, incomingData, sizeof(struct_dht20_msg));

    // Phân luồng gói ACK và gói DATA ngay khi nhận
    if (packet.payload.msgType == MSG_ACK) {
        if (ackQueue != nullptr) {
            xQueueSend(ackQueue, &packet.payload.packetId, 0);
        }
    } else {
        if (rxQueue != nullptr) {
            xQueueSend(rxQueue, &packet, 0);
        }
    }
}

bool espnowInit(bool enableQueue) {
    WiFi.mode(WIFI_STA);
    Serial.print("[ESP-NOW] MAC thiet bi: ");
    Serial.println(WiFi.macAddress());

    if (esp_now_init() != ESP_OK) {
        Serial.println("[ESP-NOW] Loi khoi tao!");
        return false;
    }

    if (enableQueue) {
        rxQueue = xQueueCreate(ESPNOW_QUEUE_SIZE, sizeof(espnow_packet_t));
        ackQueue = xQueueCreate(5, sizeof(uint32_t));
        if (rxQueue == nullptr || ackQueue == nullptr) {
            Serial.println("[ESP-NOW] Creating Queue is failed!");
            return false;
        }
        esp_now_register_recv_cb(internalOnDataRecv);
    }

    return true;
}

bool espnowAddPeer(const uint8_t* peerMac, uint8_t channel, bool encrypt) {
    if (esp_now_is_peer_exist(peerMac)) {
        return true;
    }

    esp_now_peer_info_t peerInfo = {};
    memcpy(peerInfo.peer_addr, peerMac, 6);
    peerInfo.channel = channel;
    peerInfo.encrypt = encrypt;

    return (esp_now_add_peer(&peerInfo) == ESP_OK);
}

bool espnowSend(const uint8_t* peerMac, const struct_dht20_msg& data) {
    return (esp_now_send(peerMac, (const uint8_t*)&data, sizeof(struct_dht20_msg)) == ESP_OK);
}

bool espnowSendWithAck(const uint8_t* peerMac, struct_dht20_msg& data, uint32_t timeoutMs) {
    if (ackQueue == nullptr) return false;
    xQueueReset(ackQueue);

    data.msgType = MSG_DATA;
    data.packetId = ++currentPacketId;

    if (!espnowSend(peerMac, data)) {
        return false;
    }
    uint32_t receivedAckId = 0;
    TickType_t startTick = xTaskGetTickCount();
    TickType_t totalTimeoutTicks = pdMS_TO_TICKS(timeoutMs);

    while ((xTaskGetTickCount() - startTick) < totalTimeoutTicks) {
        TickType_t remainingTicks = totalTimeoutTicks - (xTaskGetTickCount() - startTick);
        if (xQueueReceive(ackQueue, &receivedAckId, remainingTicks) == pdTRUE) {
            if (receivedAckId == data.packetId) {
                return true; // Đã nhận đúng phản hồi ACK
            }
        }
    }

    return false; // Quá thời gian chờ (Timeout)
}

bool espnowReceive(espnow_packet_t* outPacket, TickType_t ticksToWait) {
    if (rxQueue == nullptr || outPacket == nullptr) {
        return false;
    }
    return (xQueueReceive(rxQueue, outPacket, ticksToWait) == pdTRUE);
}