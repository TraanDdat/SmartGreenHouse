from datetime import datetime
import hashlib
import json
import os
import shutil
from fastapi import FastAPI, File, Form, HTTPException, UploadFile
from fastapi.responses import FileResponse, HTMLResponse
import paho.mqtt.client as mqtt
import uvicorn

app = FastAPI(title="ESP32 Central FastAPI OTA Server")

OTA_PORT = 8000
FIRMWARE_FILE = "firmware.bin"
META_FILE = "meta.json"

MQTT_BROKER = "127.0.0.1"
MQTT_PORT = 1883
MQTT_CMD_TOPIC = "esp/central/cmd"
MQTT_STATUS_TOPIC = "esp/central/ota_status"

# Bộ nhớ lưu lịch sử trạng thái OTA nhận từ ESP32
ota_logs = [
    {
        "time": datetime.now().strftime("%H:%M:%S"),
        "version": "-",
        "state": "WAITING",
        "detail": "Dang cho phan hoi tu ESP32 Central...",
    }
]

mqtt_client = mqtt.Client()


def on_connect(client, userdata, flags, reason_code):
    if reason_code == 0:
        print(f"[MQTT-Sub] Da ket noi Broker, dang lang nghe '{MQTT_STATUS_TOPIC}'")
        client.subscribe(MQTT_STATUS_TOPIC)


def on_message(client, userdata, msg):
    try:
        data = json.loads(msg.payload.decode("utf-8"))
        entry = {
            "time": datetime.now().strftime("%H:%M:%S"),
            "version": data.get("version", "?"),
            "state": data.get("state", "INFO"),
            "detail": data.get("detail", ""),
        }
        ota_logs.insert(0, entry)
        if len(ota_logs) > 10:
            ota_logs.pop()
        print(f"[ESP32-Status] [{entry['state']}] v{entry['version']}: {entry['detail']}")
    except Exception as e:
        print(f"[MQTT-Sub] Loi giai ma JSON: {e}")


@app.on_event("startup")
def start_mqtt_listener():
    mqtt_client.on_connect = on_connect
    mqtt_client.on_message = on_message
    mqtt_client.connect(MQTT_BROKER, MQTT_PORT, keepalive=60)
    mqtt_client.loop_start()


@app.on_event("shutdown")
def stop_mqtt_listener():
    mqtt_client.loop_stop()
    mqtt_client.disconnect()


def get_sha256(filepath: str) -> str:
    sha256 = hashlib.sha256()
    with open(filepath, "rb") as f:
        for chunk in iter(lambda: f.read(4096), b""):
            sha256.update(chunk)
    return sha256.hexdigest()


def load_meta() -> dict:
    if os.path.exists(META_FILE):
        with open(META_FILE, "r", encoding="utf-8") as f:
            return json.load(f)
    return {"version": "1.0.0"}


def save_meta(version: str):
    with open(META_FILE, "w", encoding="utf-8") as f:
        json.dump({"version": version}, f)


@app.get("/", response_class=HTMLResponse)
def dashboard():
    meta = load_meta()
    current_ver = meta.get("version", "1.0.0")
    exists = os.path.exists(FIRMWARE_FILE)
    size_str = f"{os.path.getsize(FIRMWARE_FILE):,} bytes" if exists else "Chua co file firmware.bin"
    sha_str = get_sha256(FIRMWARE_FILE) if exists else "N/A"

    return f"""
    <!DOCTYPE html>
    <html lang="vi">
    <head>
      <meta charset="UTF-8">
      <title>ESP32 FastAPI OTA Server</title>
      <style>
        body {{ font-family: Arial, sans-serif; background: #f2f4f8; display: flex; justify-content: center; padding: 30px 15px; margin: 0; }}
        .card {{ background: #fff; padding: 26px; border-radius: 10px; box-shadow: 0 4px 12px rgba(0,0,0,0.1); width: 100%; max-width: 560px; }}
        h2, h3 {{ margin-top: 0; color: #1a202c; }}
        .info {{ background: #edf2f7; padding: 12px; border-radius: 6px; font-size: 14px; line-height: 1.6; word-break: break-all; margin-bottom: 16px; }}
        label {{ display: block; font-weight: bold; font-size: 14px; color: #4a5568; margin-top: 10px; }}
        input[type="text"], input[type="file"] {{ width: 100%; padding: 8px; margin-top: 5px; border: 1px solid #cbd5e0; border-radius: 6px; box-sizing: border-box; }}
        button {{ width: 100%; padding: 12px; margin-top: 14px; border: none; border-radius: 6px; font-size: 15px; font-weight: bold; cursor: pointer; color: #fff; }}
        .btn-upload {{ background: #2f855a; }}
        .btn-upload:hover {{ background: #276749; }}
        .btn-ota {{ background: #2b6cb0; }}
        .btn-ota:hover {{ background: #2c5282; }}
        hr {{ border: 0; border-top: 1px solid #e2e8f0; margin: 20px 0; }}
        #msg {{ margin-top: 10px; font-weight: bold; text-align: center; color: #2b6cb0; }}
        .log-box {{ margin-top: 10px; border: 1px solid #e2e8f0; border-radius: 6px; max-height: 240px; overflow-y: auto; }}
        .log-item {{ padding: 10px 12px; border-bottom: 1px solid #edf2f7; font-size: 13px; }}
        .badge {{ display: inline-block; padding: 2px 7px; border-radius: 4px; font-weight: bold; color: #fff; font-size: 11px; margin-right: 6px; }}
        .VERIFIED, .ONLINE {{ background: #2f855a; }}
        .DOWNLOADING, .FLASHED {{ background: #2b6cb0; }}
        .ROLLBACK, .ERROR {{ background: #c53030; }}
        .WAITING {{ background: #718096; }}
      </style>
    </head>
    <body>
      <div class="card">
        <h2>ESP32 Central - FastAPI OTA</h2>
        <div class="info">
          <b>Phien ban tren Server:</b> {current_ver}<br>
          <b>File Firmware:</b> {FIRMWARE_FILE} ({size_str})<br>
          <b>SHA-256:</b> {sha_str}
        </div>

        <form id="uploadForm">
          <label>1. Nhap so phien ban moi (phai khac {current_ver}):</label>
          <input type="text" id="version" name="version" placeholder="Vi du: 1.0.2" required>
          <label>2. Chon file firmware (.bin):</label>
          <input type="file" id="file" name="file" accept=".bin" required>
          <button type="submit" class="btn-upload">Tai file .bin len Server</button>
        </form>

        <button class="btn-ota" onclick="triggerOta()">Gui lenh OTA_UPDATE qua MQTT</button>
        <div id="msg"></div>

        <hr>
        <h3>Trang thai ESP32 Central (Live)</h3>
        <div class="log-box" id="logBox"></div>
      </div>

      <script>
        document.getElementById('uploadForm').onsubmit = async (e) => {{
          e.preventDefault();
          const formData = new FormData();
          formData.append('version', document.getElementById('version').value.trim());
          formData.append('file', document.getElementById('file').files[0]);

          document.getElementById('msg').innerText = 'Dang tai file len server...';
          const res = await fetch('/upload', {{ method: 'POST', body: formData }});
          const data = await res.json();
          if (res.ok) {{
            alert(data.message);
            location.reload();
          }} else {{
            document.getElementById('msg').innerText = data.detail || 'Loi upload!';
          }}
        }};

        async function triggerOta() {{
          const res = await fetch('/trigger-ota', {{ method: 'POST' }});
          const data = await res.json();
          document.getElementById('msg').innerText = data.message || data.detail;
        }}

        async function fetchLogs() {{
          try {{
            const res = await fetch('/status');
            const logs = await res.json();
            const box = document.getElementById('logBox');
            box.innerHTML = logs.map(item => `
              <div class="log-item">
                <span class="badge ${{item.state}}">${{item.state}}</span>
                <b>[${{item.time}}] (v${{item.version}})</b><br>
                ${{item.detail}}
              </div>
            `).join('');
          }} catch (e) {{}}
        }}

        fetchLogs();
        setInterval(fetchLogs, 2000);
      </script>
    </body>
    </html>
    """


@app.get("/status")
def get_ota_status():
    return ota_logs


@app.post("/upload")
async def upload_firmware(version: str = Form(...), file: UploadFile = File(...)):
    if not file.filename.endswith(".bin"):
        raise HTTPException(status_code=400, detail="Chi chap nhan file co duoi .bin!")

    with open(FIRMWARE_FILE, "wb") as buffer:
        shutil.copyfileobj(file.file, buffer)

    save_meta(version)
    return {"status": "ok", "message": f"Da luu firmware v{version} thanh cong!"}


@app.get("/version")
def check_version():
    if not os.path.exists(FIRMWARE_FILE):
        raise HTTPException(status_code=404, detail="Khong tim thay firmware.bin")
    meta = load_meta()
    return {
        "version": meta.get("version", "1.0.0"),
        "size": os.path.getsize(FIRMWARE_FILE),
        "sha256": get_sha256(FIRMWARE_FILE),
        "url": "/firmware.bin",
    }


@app.get("/firmware.bin")
def download_firmware():
    if not os.path.exists(FIRMWARE_FILE):
        raise HTTPException(status_code=404, detail="Khong tim thay firmware.bin")
    return FileResponse(
        path=FIRMWARE_FILE,
        media_type="application/octet-stream",
        filename="firmware.bin",
    )


@app.post("/trigger-ota")
def trigger_ota():
    if not os.path.exists(FIRMWARE_FILE):
        raise HTTPException(status_code=400, detail="Loi: Chua upload file firmware.bin!")
    meta = load_meta()
    ver = meta.get("version", "1.0.0")
    info = mqtt_client.publish(MQTT_CMD_TOPIC, "OTA_UPDATE")
    if info.rc == mqtt.MQTT_ERR_SUCCESS:
        return {"status": "ok", "message": f"Da gui lenh OTA_UPDATE (v{ver}) toi ESP32!"}
    raise HTTPException(status_code=500, detail="Loi gui lenh qua Mosquitto Broker!")


if __name__ == "__main__":
    os.chdir(os.path.dirname(os.path.abspath(__file__)))
    uvicorn.run(app, host="0.0.0.0", port=OTA_PORT)