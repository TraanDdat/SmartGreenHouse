import json
import time
import threading
import paho.mqtt.client as mqtt

# Cấu hình Local Broker (trên PC)
LOCAL_BROKER = "127.0.0.1"
LOCAL_PORT = 1883
LOCAL_TELEMETRY_TOPIC = "esp/central/sensors"

# Cấu hình CoreIOT Cloud (BẮT BUỘC dùng Access Token khác với ESP32 Central)
COREIOT_HOST = "app.coreiot.io"
COREIOT_PORT = 1883
COREIOT_TOKEN = "pjmg50uzwz2wscjpu9cc"  # <-- Tạo device riêng trên CoreIOT để lấy token này
COREIOT_TELEMETRY_TOPIC = "esp/telemetry"

aggregated_devices = {}
data_lock = threading.Lock()

# --- 1. KẾT NỐI COREIOT CLOUD (CHỈ ĐẨY TELEMETRY) ---
cloud_client = mqtt.Client(client_id="PC_Telemetry_Bridge")
cloud_client.username_pw_set(COREIOT_TOKEN)

def on_cloud_connect(client, userdata, flags, reason_code):
    if reason_code == 0:
        print("[CoreIOT] PC Bridge da ket noi Cloud MQTT thanh cong!")
    else:
        print(f"[CoreIOT] Loi ket noi Cloud: {reason_code}")

cloud_client.on_connect = on_cloud_connect

# --- 2. KẾT NỐI MẠNG LOCAL (ESP32 CENTRAL) ---
local_client = mqtt.Client(client_id="PC_Local_Bridge")

def on_local_connect(client, userdata, flags, reason_code):
    if reason_code == 0:
        print("[Local MQTT] Da ket noi Broker noi bo!")
        client.subscribe(LOCAL_TELEMETRY_TOPIC)

def on_local_message(client, userdata, msg):
    try:
        data = json.loads(msg.payload.decode("utf-8"))
        mac = data.get("sensor_mac", "UNKNOWN")

        with data_lock:
            aggregated_devices[mac] = {
                "temperature": data.get("temperature"),
                "humidity": data.get("humidity"),
                "soil_moisture": data.get("soil_moisture"),
                "pump_state": data.get("pump_state"),
                "fan_state": data.get("fan_state"),
                "ai_state_code": data.get("ai_state_code", 0),
                "ai_state": data.get("ai_state", "NORMAL"),
                "ai_confidence": data.get("ai_confidence", 0.0)
            }
        print(f"[Local -> PC] Nhan du lieu tu {mac}: {data}")
    except Exception as e:
        print(f"[Local Parse Error] {e}")

local_client.on_connect = on_local_connect
local_client.on_message = on_local_message

# --- 3. TỔNG HỢP VÀ GỬI TELEMETRY LÊN COREIOT ---
def telemetry_aggregator_loop():
    while True:
        time.sleep(5)
        with data_lock:
            if not aggregated_devices:
                continue

            temps = [d["temperature"] for d in aggregated_devices.values() if d["temperature"] is not None]
            humids = [d["humidity"] for d in aggregated_devices.values() if d["humidity"] is not None]
            soils = [d["soil_moisture"] for d in aggregated_devices.values() if d["soil_moisture"] is not None]
            latest = list(aggregated_devices.values())[-1]

            telemetry_payload = {
                "temperature": round(sum(temps) / len(temps), 2) if temps else 0,
                "humidity": round(sum(humids) / len(humids), 2) if humids else 0,
                "soil_moisture": round(sum(soils) / len(soils), 2) if soils else 0,
                "pump_state": latest["pump_state"],
                "fan_state": latest["fan_state"],
                "ai_state_code": latest["ai_state_code"],
                "ai_state": latest["ai_state"],
                "ai_confidence": latest["ai_confidence"]
            }

        if cloud_client.is_connected():
            cloud_client.publish(COREIOT_TELEMETRY_TOPIC, json.dumps(telemetry_payload))
            print(f"[PC -> CoreIOT] Da gui telemetry: {telemetry_payload}")

if __name__ == "__main__":
    local_client.connect(LOCAL_BROKER, LOCAL_PORT, 60)
    cloud_client.connect(COREIOT_HOST, COREIOT_PORT, 60)

    local_client.loop_start()
    cloud_client.loop_start()

    try:
        telemetry_aggregator_loop()
    except KeyboardInterrupt:
        local_client.loop_stop()
        cloud_client.loop_stop()