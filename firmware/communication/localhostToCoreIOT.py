import json
import time
import threading
import paho.mqtt.client as mqtt

# Cấu hình Local Broker (trên PC)
LOCAL_BROKER = "127.0.0.1"
LOCAL_PORT = 1883
LOCAL_TELEMETRY_TOPIC = "esp/central/sensors"
LOCAL_CONTROL_TOPIC = "esp/central/control"

# Cấu hình CoreIOT Single Device (TẮT tùy chọn "Is gateway" trên CoreIOT)
COREIOT_HOST = "app.coreiot.io"
COREIOT_PORT = 1883
COREIOT_TOKEN = "uj8vx5jhfidd61imm3k8"

aggregated_devices = {}
device_state = {"pump": False, "fan": False}
data_lock = threading.Lock()

def parse_rpc_bool(raw_params) -> bool:
    if isinstance(raw_params, dict):
        return bool(raw_params.get("state", raw_params.get("enabled", False)))
    if isinstance(raw_params, str):
        return raw_params.strip().lower() == "true"
    return bool(raw_params)

# --- 1. KẾT NỐI COREIOT CLOUD (SINGLE DEVICE API) ---
cloud_client = mqtt.Client(client_id="PC_IoT_Gateway")
cloud_client.username_pw_set(COREIOT_TOKEN)

def on_cloud_connect(client, userdata, flags, reason_code):
    if reason_code == 0:
        print("[CoreIOT] Da ket noi Cloud MQTT (Single Device)!")
        client.subscribe("v1/devices/me/rpc/request/+")
    else:
        print(f"[CoreIOT] Loi ket noi: {reason_code}")

def on_cloud_message(client, userdata, msg):
    topic = msg.topic
    if topic.startswith("v1/devices/me/rpc/request/"):
        request_id = topic.split("/")[-1]
        response_topic = f"v1/devices/me/rpc/response/{request_id}"

        try:
            raw_text = msg.payload.decode("utf-8")
            print(f"[CoreIOT -> PC] Nhan RPC tho: {raw_text}")
            payload = json.loads(raw_text)

            method = payload.get("method")
            target_val = parse_rpc_bool(payload.get("params", False))

            local_cmd = {}
            rpc_reply = {}

            if method == "setPump":
                device_state["pump"] = target_val
                local_cmd["pump"] = target_val
                rpc_reply["pump_state"] = target_val
            elif method == "setFan":
                device_state["fan"] = target_val
                local_cmd["fan"] = target_val
                rpc_reply["fan_state"] = target_val
            else:
                return

            # Gửi lệnh xuống ESP32 Central qua Local MQTT
            local_client.publish(LOCAL_CONTROL_TOPIC, json.dumps(local_cmd))
            print(f"[PC -> Local MQTT] Da day lenh: {local_cmd}")

            # Phản hồi Two-Way RPC về CoreIOT để cập nhật trạng thái nút nhấn
            client.publish(response_topic, json.dumps(rpc_reply))
        except Exception as e:
            print(f"[CoreIOT RPC Error] {e}")

cloud_client.on_connect = on_cloud_connect
cloud_client.on_message = on_cloud_message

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
            cloud_client.publish("esp/telemetry", json.dumps(telemetry_payload))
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