#ifndef _COMMON_
#define _COMMON_
#include <Arduino.h>
#include <esp_now.h>

#define BOOT_BTN_PIN 0
#define BAUDRATE 115200
#define NEO_PIN 48
#define LED_COUNT 1
#define ESPNOW_QUEUE_SIZE 10

// Phân loại gói tin: Dữ liệu chính hay Gói xác nhận ACK
enum MsgType : uint8_t {
    MSG_DATA = 0,
    MSG_ACK  = 1,
    MSG_CONTROL = 2,
    MSG_TYPE_TELEMETRY = 3
};

typedef struct struct_dht20_msg {
    MsgType msgType;      // Phân biệt gói dữ liệu và gói ACK
    uint32_t packetId;    // Số thứ tự gói tin để khớp ACK
    float temperature;
    float humidity;
    float soilMoisture;
    bool pumpState;
    bool fanState;
} struct_dht20_msg;

typedef struct espnow_packet_t {
    uint8_t src_mac[6];
    struct_dht20_msg payload;
} espnow_packet_t;

typedef void (*EspNowRecvCallback)(const uint8_t* mac, const struct_dht20_msg& data);

bool espnowInit(bool enableQueue = true);
bool espnowAddPeer(const uint8_t* peerMac, uint8_t channel = 0, bool encrypt = false);
bool espnowSend(const uint8_t* peerMac, const struct_dht20_msg& data);
// Hàm gửi dữ liệu và chặn chờ ACK trong khoảng thời gian timeoutMs
bool espnowSendWithAck(const uint8_t* peerMac, struct_dht20_msg& data, uint32_t timeoutMs = 500);
// Hàm lấy gói tin từ Queue (dùng trong FreeRTOS Task của Receiver)
bool espnowReceive(espnow_packet_t* outPacket, TickType_t ticksToWait = portMAX_DELAY);
#endif