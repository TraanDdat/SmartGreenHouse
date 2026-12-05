import json
import time
import paho.mqtt.client as mqtt

# ================= CẤU HÌNH KẾT NỐI =================
MQTT_HOST = "app.coreiot.io"  # Đổi lại nếu CoreIOT của bạn dùng domain khác
MQTT_PORT = 1883
ACCESS_TOKEN = "uj8vx5jhfidd61imm3k8"

# ================= TRẠNG THÁI GIẢ LẬP =================
state = {
    "temperature": 28.0,
    "humidity": 60.0,
    "pump_state": False,
    "fan_state": False
}

def publish_telemetry(client):
    payload = json.dumps(state)
    client.publish("v1/devices/me/telemetry", payload, qos=1)
    print(f"[GỬI TELEMETRY] -> {payload}")

def on_connect(client, userdata, flags, rc):
    if rc == 0:
        print(f"✅ Đã kết nối thành công tới CoreIOT ({MQTT_HOST})")
        # Đăng ký lắng nghe lệnh RPC từ server và Dashboard
        client.subscribe("v1/devices/me/rpc/request/+")
        # Gửi trạng thái ban đầu lên server
        publish_telemetry(client)
    else:
        print(f"❌ Kết nối thất bại, mã lỗi rc = {rc}")

def on_message(client, userdata, msg):
    topic = msg.topic
    payload = json.loads(msg.payload.decode("utf-8"))
    print(f"\n[NHẬN RPC] Topic: {topic} | Nội dung: {payload}")

    method = payload.get("method")
    params = payload.get("params")
    request_id = topic.split("/")[-1]

    # Xử lý lệnh bật/tắt Bơm
    if method == "setPump":
        state["pump_state"] = bool(params)
        print(f"👉 Đã chuyển trạng thái BƠM (pump_state) = {state['pump_state']}")

    # Xử lý lệnh bật/tắt Quạt
    elif method == "setFan":
        state["fan_state"] = bool(params)
        print(f"👉 Đã chuyển trạng thái QUẠT (fan_state) = {state['fan_state']}")

    # 1. Phản hồi xác nhận đã nhận RPC để nút bấm không bị báo Timeout
    client.publish(f"v1/devices/me/rpc/response/{request_id}", json.dumps({"success": True}), qos=1)
    
    # 2. Gửi ngay telemetry trạng thái mới để đồng bộ Power button và chống lặp RPC
    publish_telemetry(client)

# Khởi tạo MQTT Client (tương thích cả paho-mqtt 1.x và 2.x)
try:
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION1)
except AttributeError:
    client = mqtt.Client()

client.username_pw_set(ACCESS_TOKEN)
client.on_connect = on_connect
client.on_message = on_message

client.connect(MQTT_HOST, MQTT_PORT, 60)
client.loop_start()

# ================= MENU CHẠY KỊCH BẢN TEST =================
time.sleep(1)
try:
    while True:
        print("\n" + "="*50)
        print("CHỌN KỊCH BẢN TEST:")
        print("  1. Bình thường (Temp: 28°C, Hum: 60%) -> Tắt cả Bơm & Quạt")
        print("  2. Nóng vượt ngưỡng (Temp: 38°C, Hum: 60%) -> Tự bật Quạt")
        print("  3. Khô dưới ngưỡng (Temp: 28°C, Hum: 35%) -> Tự bật Bơm")
        print("  4. Cả 2 vượt ngưỡng (Temp: 39°C, Hum: 30%) -> Tự bật cả 2")
        print("  5. Gửi lại dữ liệu hiện tại (Test chống gửi lặp RPC)")
        print("  6. Nhập tay nhiệt độ & độ ẩm tùy ý")
        print("  0. Thoát")
        
        choice = input("Nhập lựa chọn (0-6): ").strip()

        if choice == "1":
            state["temperature"], state["humidity"] = 28.0, 60.0
            publish_telemetry(client)
        elif choice == "2":
            state["temperature"], state["humidity"] = 38.0, 60.0
            publish_telemetry(client)
        elif choice == "3":
            state["temperature"], state["humidity"] = 28.0, 35.0
            publish_telemetry(client)
        elif choice == "4":
            state["temperature"], state["humidity"] = 39.0, 30.0
            publish_telemetry(client)
        elif choice == "5":
            publish_telemetry(client)
        elif choice == "6":
            t = float(input("  Nhập nhiệt độ (°C): "))
            h = float(input("  Nhập độ ẩm (%): "))
            state["temperature"], state["humidity"] = t, h
            publish_telemetry(client)
        elif choice == "0":
            break
        
        time.sleep(1)  # Chờ 1 giây để nhận và in log RPC phản hồi từ CoreIOT

except KeyboardInterrupt:
    pass
finally:
    client.loop_stop()
    client.disconnect()
    print("\nĐã ngắt kết nối.")