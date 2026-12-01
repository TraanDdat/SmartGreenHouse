import json
import paho.mqtt.client as mqtt

LOCAL_BROKER = "127.0.0.1"
LOCAL_PORT   = 1883
LOCAL_TOPIC  = "esp/central/sensors"
LOCAL_USER   = None
LOCAL_PASS   = None

COREIOT_HOST      = "app.coreiot.io"
COREIOT_PORT      = 1883
COREIOT_CLIENT_ID = "SensorNode_1"
COREIOT_USERNAME  = "admin"
COREIOT_PASSWORD  = "admin"
COREIOT_TOPIC     = "v1/devices/me/telemetry"

cloud_client = mqtt.Client(client_id=COREIOT_CLIENT_ID)
local_client = mqtt.Client(client_id="PC_Local_Mosquitto_Listener")

cloud_client.username_pw_set(username=COREIOT_USERNAME, password=COREIOT_PASSWORD)

if LOCAL_USER and LOCAL_PASS:
    local_client.username_pw_set(username=LOCAL_USER, password=LOCAL_PASS)

def on_cloud_connect(client, userdata, flags, reason_code):
    if reason_code == 0:
        print(f"[CoreIoT] Successfully connect to {COREIOT_HOST} (User: {COREIOT_USERNAME})!")
    else:
        print(f"[CoreIoT] Error with code: {reason_code}")

def on_cloud_disconnect(client, userdata, flags, reason_code):
    print(f"[CoreIoT] Disconnecting (rc={reason_code}). Reconnecting...")

def on_local_connect(client, userdata, flags, reason_code):
    if reason_code == 0:
        print(f"[Local] Connected to Mosquitto Broker ({LOCAL_BROKER}:{LOCAL_PORT})")
        client.subscribe(LOCAL_TOPIC)
        print(f"[Local] Listening to Topic: {LOCAL_TOPIC}")
    else:
        print(f"[Local] Error connecting to Mosquitto with code: {reason_code}")

def on_local_message(client, userdata, msg):
    raw_payload = msg.payload.decode("utf-8", errors="ignore")
    print(f"\n[ESP32 -> PC] Received: {raw_payload}")

    try:
        data = json.loads(raw_payload)

        telemetry_payload = {
            "sensor_mac": data.get("sensor_mac", "UNKNOWN"),
            "packet_id":  data.get("packet_id", 0),
            "temperature":  data.get("temperature", 0.0),
            "humidity":  data.get("humidity", 0.0),
        }

        payload_str = json.dumps(telemetry_payload)

        if cloud_client.is_connected():
            info = cloud_client.publish(COREIOT_TOPIC, payload_str, qos=1)
            info.wait_for_publish(timeout=2.0)
            print(f"[PC -> CoreIoT] Pushing to CoreIOT: {payload_str}")
        else:
            print("[Warning] Disconnecting to CoreIOT, ignore this message!")

    except json.JSONDecodeError:
        print("[Error] Message is invalid!")
    except Exception as e:
        print(f"[System Error] {e}")

cloud_client.on_connect    = on_cloud_connect
cloud_client.on_disconnect = on_cloud_disconnect

local_client.on_connect    = on_local_connect
local_client.on_message    = on_local_message

def main():
    print("Starting connection from ESP Central to CoreIOT...")

    cloud_client.connect_async(COREIOT_HOST, COREIOT_PORT, keepalive=60)
    cloud_client.loop_start()

    local_client.connect(LOCAL_BROKER, LOCAL_PORT, keepalive=60)
    try:
        local_client.loop_forever()
    except KeyboardInterrupt:
        print("\nStopping Program...")
        local_client.disconnect()
        cloud_client.loop_stop()
        cloud_client.disconnect()

if __name__ == "__main__":
    main()