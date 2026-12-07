from datetime import datetime
import hashlib
import json
import os
import shutil
from fastapi import FastAPI, File, Form, HTTPException, UploadFile
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import FileResponse, HTMLResponse
import paho.mqtt.client as mqtt
import uvicorn

app = FastAPI(title="ESP32 Central FastAPI OTA Server")

# Enable CORS so external dashboards (e.g. CoreIOT / React) can access APIs seamlessly
app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],
    allow_credentials=True,
    allow_methods=["*"],
    allow_headers=["*"],
)

OTA_PORT = 8080
FIRMWARE_FILE = "firmware.bin"
META_FILE = "meta.json"

MQTT_BROKER = "127.0.0.1"
MQTT_PORT = 1883
MQTT_CMD_TOPIC = "esp/central/cmd"
MQTT_STATUS_TOPIC = "esp/central/ota_status"

# In-memory store for OTA telemetry logs received from ESP32 Central
ota_logs = [
    {
        "time": datetime.now().strftime("%H:%M:%S"),
        "version": "-",
        "state": "WAITING",
        "detail": "Waiting for telemetry feedback from ESP32 Central...",
    }
]

mqtt_client = mqtt.Client()


def on_connect(client, userdata, flags, reason_code):
    if reason_code == 0:
        print(f"[MQTT-Sub] Connected to Broker, listening on '{MQTT_STATUS_TOPIC}'")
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
        if len(ota_logs) > 20:
            ota_logs.pop()
        print(f"[ESP32-Status] [{entry['state']}] v{entry['version']}: {entry['detail']}")
    except Exception as e:
        print(f"[MQTT-Sub] JSON decode error: {e}")


@app.on_event("startup")
def start_mqtt_listener():
    try:
        mqtt_client.on_connect = on_connect
        mqtt_client.on_message = on_message
        mqtt_client.connect(MQTT_BROKER, MQTT_PORT, keepalive=60)
        mqtt_client.loop_start()
    except Exception as e:
        print(f"[MQTT-Sub] Warning: Could not connect to MQTT Broker ({e})")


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
    size_str = f"{os.path.getsize(FIRMWARE_FILE):,} bytes" if exists else "No firmware.bin uploaded"
    sha_str = get_sha256(FIRMWARE_FILE) if exists else "N/A"
    file_badge = "READY" if exists else "MISSING"
    badge_class = "badge-ready" if exists else "badge-missing"

    return f"""
    <!DOCTYPE html>
    <html lang="en">
    <head>
      <meta charset="UTF-8">
      <meta name="viewport" content="width=device-width, initial-scale=1.0">
      <title>ESP32 Central — OTA Firmware Control</title>
      <link rel="preconnect" href="https://fonts.googleapis.com">
      <link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
      <link href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600;700&family=JetBrains+Mono:wght@400;500;600&display=swap" rel="stylesheet">
      <style>
        :root {{
          --bg-base: #090d16;
          --bg-card: rgba(15, 23, 42, 0.78);
          --bg-elevated: rgba(30, 41, 59, 0.65);
          --border-subtle: rgba(148, 163, 184, 0.14);
          --border-focus: #10b981;
          --text-primary: #f8fafc;
          --text-secondary: #94a3b8;
          --text-muted: #64748b;
          --emerald: #10b981;
          --emerald-hover: #059669;
          --blue: #3b82f6;
          --blue-hover: #2563eb;
          --amber: #f59e0b;
          --rose: #f43f5e;
        }}

        * {{
          box-sizing: border-box;
          margin: 0;
          padding: 0;
        }}

        body {{
          font-family: 'Inter', -apple-system, BlinkMacSystemFont, sans-serif;
          background-color: var(--bg-base);
          background-image:
            radial-gradient(circle at 15% 15%, rgba(16, 185, 129, 0.10), transparent 38%),
            radial-gradient(circle at 85% 85%, rgba(59, 130, 246, 0.10), transparent 38%);
          color: var(--text-primary);
          min-height: 100vh;
          display: flex;
          justify-content: center;
          align-items: flex-start;
          padding: 36px 16px;
        }}

        .container {{
          width: 100%;
          max-width: 960px;
          display: flex;
          flex-direction: column;
          gap: 20px;
        }}

        /* Top Header */
        .header {{
          display: flex;
          flex-wrap: wrap;
          justify-content: space-between;
          align-items: center;
          gap: 16px;
          background: var(--bg-card);
          backdrop-filter: blur(16px);
          border: 1px solid var(--border-subtle);
          border-radius: 16px;
          padding: 20px 24px;
        }}

        .brand {{
          display: flex;
          align-items: center;
          gap: 14px;
        }}

        .brand-icon {{
          width: 44px;
          height: 44px;
          border-radius: 12px;
          background: linear-gradient(135deg, rgba(16, 185, 129, 0.2), rgba(59, 130, 246, 0.2));
          border: 1px solid rgba(16, 185, 129, 0.35);
          display: flex;
          align-items: center;
          justify-content: center;
          color: var(--emerald);
        }}

        .brand h1 {{
          font-size: 18px;
          font-weight: 700;
          letter-spacing: -0.02em;
        }}

        .brand p {{
          font-size: 13px;
          color: var(--text-secondary);
          margin-top: 2px;
        }}

        .status-pill {{
          display: inline-flex;
          align-items: center;
          gap: 8px;
          padding: 6px 12px;
          border-radius: 999px;
          background: rgba(16, 185, 129, 0.12);
          border: 1px solid rgba(16, 185, 129, 0.28);
          color: #34d399;
          font-size: 12px;
          font-weight: 600;
        }}

        .pulse-dot {{
          width: 8px;
          height: 8px;
          border-radius: 50%;
          background: #10b981;
          box-shadow: 0 0 0 0 rgba(16, 185, 129, 0.7);
          animation: pulse 2s infinite;
        }}

        @keyframes pulse {{
          0% {{ box-shadow: 0 0 0 0 rgba(16, 185, 129, 0.7); }}
          70% {{ box-shadow: 0 0 0 8px rgba(16, 185, 129, 0); }}
          100% {{ box-shadow: 0 0 0 0 rgba(16, 185, 129, 0); }}
        }}

        /* Main Grid */
        .grid {{
          display: grid;
          grid-template-columns: 1fr 1.1fr;
          gap: 20px;
        }}

        @media (max-width: 820px) {{
          .grid {{ grid-template-columns: 1fr; }}
        }}

        .card {{
          background: var(--bg-card);
          backdrop-filter: blur(16px);
          border: 1px solid var(--border-subtle);
          border-radius: 16px;
          padding: 24px;
          display: flex;
          flex-direction: column;
          gap: 18px;
        }}

        .card-header {{
          display: flex;
          justify-content: space-between;
          align-items: center;
        }}

        .card-title {{
          font-size: 14px;
          font-weight: 600;
          text-transform: uppercase;
          letter-spacing: 0.06em;
          color: var(--text-secondary);
          display: flex;
          align-items: center;
          gap: 8px;
        }}

        /* Metadata Box */
        .meta-panel {{
          background: var(--bg-elevated);
          border: 1px solid var(--border-subtle);
          border-radius: 12px;
          padding: 16px;
          display: flex;
          flex-direction: column;
          gap: 12px;
        }}

        .meta-row {{
          display: flex;
          justify-content: space-between;
          align-items: center;
          font-size: 13px;
        }}

        .meta-label {{
          color: var(--text-secondary);
        }}

        .meta-value {{
          font-weight: 600;
          color: var(--text-primary);
          font-family: 'JetBrains Mono', monospace;
        }}

        .version-tag {{
          background: rgba(59, 130, 246, 0.16);
          color: #60a5fa;
          border: 1px solid rgba(59, 130, 246, 0.3);
          padding: 2px 10px;
          border-radius: 6px;
          font-size: 13px;
        }}

        .badge-ready {{
          background: rgba(16, 185, 129, 0.16);
          color: #34d399;
          border: 1px solid rgba(16, 185, 129, 0.3);
          padding: 2px 8px;
          border-radius: 6px;
          font-size: 11px;
        }}

        .badge-missing {{
          background: rgba(244, 63, 94, 0.16);
          color: #fb7185;
          border: 1px solid rgba(244, 63, 94, 0.3);
          padding: 2px 8px;
          border-radius: 6px;
          font-size: 11px;
        }}

        .sha-box {{
          background: rgba(9, 13, 22, 0.65);
          border: 1px solid var(--border-subtle);
          border-radius: 8px;
          padding: 10px 12px;
          display: flex;
          align-items: center;
          justify-content: space-between;
          gap: 10px;
        }}

        .sha-text {{
          font-family: 'JetBrains Mono', monospace;
          font-size: 11px;
          color: var(--text-secondary);
          overflow: hidden;
          text-overflow: ellipsis;
          white-space: nowrap;
        }}

        .btn-icon {{
          background: rgba(148, 163, 184, 0.12);
          border: 1px solid var(--border-subtle);
          color: var(--text-primary);
          border-radius: 6px;
          padding: 5px 8px;
          font-size: 11px;
          cursor: pointer;
          transition: all 0.15s ease;
          flex-shrink: 0;
        }}

        .btn-icon:hover {{
          background: rgba(148, 163, 184, 0.22);
        }}

        /* Form Elements */
        .form-group {{
          display: flex;
          flex-direction: column;
          gap: 7px;
        }}

        label {{
          font-size: 13px;
          font-weight: 500;
          color: var(--text-secondary);
        }}

        input[type="text"] {{
          width: 100%;
          background: rgba(9, 13, 22, 0.7);
          border: 1px solid var(--border-subtle);
          border-radius: 10px;
          padding: 11px 14px;
          color: var(--text-primary);
          font-family: 'JetBrains Mono', monospace;
          font-size: 13px;
          outline: none;
          transition: border-color 0.2s;
        }}

        input[type="text"]:focus {{
          border-color: var(--border-focus);
        }}

        /* Custom Dropzone */
        .dropzone {{
          border: 1.5px dashed rgba(148, 163, 184, 0.3);
          border-radius: 12px;
          padding: 20px 16px;
          text-align: center;
          background: rgba(9, 13, 22, 0.45);
          cursor: pointer;
          transition: all 0.2s ease;
          position: relative;
        }}

        .dropzone:hover, .dropzone.dragover {{
          border-color: var(--emerald);
          background: rgba(16, 185, 129, 0.06);
        }}

        .dropzone input[type="file"] {{
          position: absolute;
          inset: 0;
          opacity: 0;
          cursor: pointer;
          width: 100%;
          height: 100%;
        }}

        .dropzone-title {{
          font-size: 13px;
          font-weight: 600;
          color: var(--text-primary);
          margin-top: 6px;
        }}

        .dropzone-sub {{
          font-size: 12px;
          color: var(--text-muted);
          margin-top: 3px;
        }}

        /* Buttons */
        .btn {{
          width: 100%;
          padding: 12px 16px;
          border: none;
          border-radius: 10px;
          font-family: 'Inter', sans-serif;
          font-size: 14px;
          font-weight: 600;
          cursor: pointer;
          display: inline-flex;
          align-items: center;
          justify-content: center;
          gap: 8px;
          transition: all 0.2s ease;
        }}

        .btn-primary {{
          background: var(--emerald);
          color: #042f2e;
        }}

        .btn-primary:hover {{
          background: #34d399;
          transform: translateY(-1px);
        }}

        .btn-deploy {{
          background: linear-gradient(135deg, #2563eb, #3b82f6);
          color: #ffffff;
          box-shadow: 0 4px 14px rgba(59, 130, 246, 0.28);
        }}

        .btn-deploy:hover {{
          background: linear-gradient(135deg, #1d4ed8, #2563eb);
          transform: translateY(-1px);
        }}

        .divider {{
          height: 1px;
          background: var(--border-subtle);
          margin: 2px 0;
        }}

        /* Notification Banner */
        .alert {{
          padding: 11px 14px;
          border-radius: 10px;
          font-size: 13px;
          font-weight: 500;
          display: none;
          align-items: center;
          gap: 8px;
        }}

        .alert.show {{
          display: flex;
        }}

        .alert-info {{
          background: rgba(59, 130, 246, 0.14);
          border: 1px solid rgba(59, 130, 246, 0.3);
          color: #93c5fd;
        }}

        .alert-success {{
          background: rgba(16, 185, 129, 0.14);
          border: 1px solid rgba(16, 185, 129, 0.3);
          color: #6ee7b7;
        }}

        .alert-error {{
          background: rgba(244, 63, 94, 0.14);
          border: 1px solid rgba(244, 63, 94, 0.3);
          color: #fda4af;
        }}

        /* Live Telemetry Log Feed */
        .log-container {{
          background: rgba(9, 13, 22, 0.72);
          border: 1px solid var(--border-subtle);
          border-radius: 12px;
          height: 455px;
          overflow-y: auto;
          padding: 12px;
          display: flex;
          flex-direction: column;
          gap: 10px;
        }}

        .log-container::-webkit-scrollbar {{
          width: 6px;
        }}

        .log-container::-webkit-scrollbar-thumb {{
          background: rgba(148, 163, 184, 0.2);
          border-radius: 999px;
        }}

        .log-item {{
          background: rgba(30, 41, 59, 0.5);
          border: 1px solid var(--border-subtle);
          border-radius: 10px;
          padding: 12px 14px;
          display: flex;
          flex-direction: column;
          gap: 6px;
          transition: border-color 0.2s;
        }}

        .log-item:hover {{
          border-color: rgba(148, 163, 184, 0.28);
        }}

        .log-top {{
          display: flex;
          justify-content: space-between;
          align-items: center;
          gap: 8px;
        }}

        .log-meta {{
          display: flex;
          align-items: center;
          gap: 8px;
        }}

        .log-time {{
          font-family: 'JetBrains Mono', monospace;
          font-size: 11px;
          color: var(--text-muted);
        }}

        .log-ver {{
          font-family: 'JetBrains Mono', monospace;
          font-size: 11px;
          color: var(--text-secondary);
          background: rgba(148, 163, 184, 0.12);
          padding: 1px 6px;
          border-radius: 4px;
        }}

        .log-detail {{
          font-size: 13px;
          color: var(--text-primary);
          line-height: 1.45;
        }}

        .state-badge {{
          font-family: 'JetBrains Mono', monospace;
          font-size: 10px;
          font-weight: 600;
          padding: 2px 8px;
          border-radius: 5px;
          letter-spacing: 0.04em;
          text-transform: uppercase;
        }}

        .VERIFIED, .ONLINE {{
          background: rgba(16, 185, 129, 0.18);
          color: #34d399;
          border: 1px solid rgba(16, 185, 129, 0.35);
        }}

        .DOWNLOADING, .FLASHED {{
          background: rgba(59, 130, 246, 0.18);
          color: #60a5fa;
          border: 1px solid rgba(59, 130, 246, 0.35);
        }}

        .ROLLBACK, .ERROR {{
          background: rgba(244, 63, 94, 0.18);
          color: #fb7185;
          border: 1px solid rgba(244, 63, 94, 0.35);
        }}

        .WAITING, .INFO {{
          background: rgba(148, 163, 184, 0.18);
          color: #cbd5e1;
          border: 1px solid rgba(148, 163, 184, 0.3);
        }}

        .topic-footer {{
          display: flex;
          flex-wrap: wrap;
          justify-content: space-between;
          gap: 8px;
          font-family: 'JetBrains Mono', monospace;
          font-size: 11px;
          color: var(--text-muted);
          padding-top: 4px;
        }}
      </style>
    </head>
    <body>
      <div class="container">
        <!-- Header -->
        <header class="header">
          <div class="brand">
            <div class="brand-icon">
              <svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
                <rect x="4" y="4" width="16" height="16" rx="2"></rect>
                <rect x="9" y="9" width="6" height="6"></rect>
                <path d="M9 1v3M15 1v3M9 20v3M15 20v3M20 9h3M20 14h3M1 9h3M1 14h3"></path>
              </svg>
            </div>
            <div>
              <h1>ESP32 Central — OTA Firmware Server</h1>
              <p>Over-The-Air Binary Registry &amp; MQTT Deployment Gateway</p>
            </div>
          </div>
          <div class="status-pill">
            <span class="pulse-dot"></span>
            <span>BROKER: {MQTT_BROKER}:{MQTT_PORT}</span>
          </div>
        </header>

        <!-- Main Grid -->
        <div class="grid">
          <!-- Left Column: Firmware Registry & Upload -->
          <section class="card">
            <div class="card-header">
              <span class="card-title">
                <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                  <path d="M21 16V8a2 2 0 0 0-1-1.73l-7-4a2 2 0 0 0-2 0l-7 4A2 2 0 0 0 3 8v8a2 2 0 0 0 1 1.73l7 4a2 2 0 0 0 2 0l7-4A2 2 0 0 0 21 16z"></path>
                </svg>
                Active Firmware Package
              </span>
              <span class="{badge_class}">{file_badge}</span>
            </div>

            <div class="meta-panel">
              <div class="meta-row">
                <span class="meta-label">Target Version</span>
                <span class="meta-value version-tag">v{current_ver}</span>
              </div>
              <div class="meta-row">
                <span class="meta-label">Binary Artifact</span>
                <span class="meta-value">{FIRMWARE_FILE}</span>
              </div>
              <div class="meta-row">
                <span class="meta-label">Payload Size</span>
                <span class="meta-value">{size_str}</span>
              </div>
              <div class="form-group" style="margin-top: 2px;">
                <span class="meta-label" style="font-size: 12px;">SHA-256 Checksum</span>
                <div class="sha-box">
                  <span class="sha-text" id="shaValue" title="{sha_str}">{sha_str}</span>
                  <button type="button" class="btn-icon" onclick="copySha()">Copy</button>
                </div>
              </div>
            </div>

            <form id="uploadForm" style="display: flex; flex-direction: column; gap: 14px;">
              <div class="form-group">
                <label for="version">1. New Release Version (must differ from v{current_ver})</label>
                <input type="text" id="version" name="version" placeholder="e.g. 1.0.2" required>
              </div>

              <div class="form-group">
                <label>2. Compiled Firmware Binary (.bin)</label>
                <div class="dropzone" id="dropzone">
                  <input type="file" id="file" name="file" accept=".bin" required onchange="updateFileName(this)">
                  <svg width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="#10b981" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
                    <path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"></path>
                    <polyline points="17 8 12 3 7 8"></polyline>
                    <line x1="12" y1="3" x2="12" y2="15"></line>
                  </svg>
                  <div class="dropzone-title" id="fileLabel">Click to browse or drag &amp; drop .bin file</div>
                  <div class="dropzone-sub">Only compiled ESP32 binary images (*.bin) are accepted</div>
                </div>
              </div>

              <button type="submit" class="btn btn-primary">
                <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2">
                  <path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"></path>
                  <polyline points="17 8 12 3 7 8"></polyline>
                  <line x1="12" y1="3" x2="12" y2="15"></line>
                </svg>
                Upload Binary to Server
              </button>
            </form>

            <div class="divider"></div>

            <button type="button" class="btn btn-deploy" onclick="triggerOta()">
              <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2">
                <polygon points="5 3 19 12 5 21 5 3"></polygon>
              </svg>
              Trigger OTA_UPDATE via MQTT
            </button>

            <div id="msg" class="alert"></div>
          </section>

          <!-- Right Column: Live ESP32 Telemetry Logs -->
          <section class="card">
            <div class="card-header">
              <span class="card-title">
                <svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                  <polyline points="22 12 18 12 15 21 9 3 6 12 2 12"></polyline>
                </svg>
                ESP32 Central Live Status
              </span>
              <span style="font-size: 11px; color: var(--text-muted); font-family: 'JetBrains Mono', monospace;">POLLING: 2.0s</span>
            </div>

            <div class="log-container" id="logBox"></div>

            <div class="topic-footer">
              <span>CMD: {MQTT_CMD_TOPIC}</span>
              <span>SUB: {MQTT_STATUS_TOPIC}</span>
            </div>
          </section>
        </div>
      </div>

      <script>
        function showAlert(text, type = 'info') {{
          const msgEl = document.getElementById('msg');
          msgEl.className = `alert show alert-${{type}}`;
          msgEl.innerText = text;
        }}

        function updateFileName(input) {{
          const label = document.getElementById('fileLabel');
          if (input.files && input.files.length > 0) {{
            const file = input.files[0];
            label.innerText = `${{file.name}} (${{(file.size / 1024).toFixed(1)}} KB)`;
            label.style.color = '#34d399';
          }}
        }}

        const dropzone = document.getElementById('dropzone');
        ['dragenter', 'dragover'].forEach(evt => {{
          dropzone.addEventListener(evt, (e) => {{
            e.preventDefault();
            dropzone.classList.add('dragover');
          }});
        }});
        ['dragleave', 'drop'].forEach(evt => {{
          dropzone.addEventListener(evt, () => dropzone.classList.remove('dragover'));
        }});

        function copySha() {{
          const sha = document.getElementById('shaValue').innerText;
          if (!sha || sha === 'N/A') return;
          navigator.clipboard.writeText(sha);
          showAlert('SHA-256 checksum copied to clipboard.', 'success');
        }}

        document.getElementById('uploadForm').onsubmit = async (e) => {{
          e.preventDefault();
          const formData = new FormData();
          formData.append('version', document.getElementById('version').value.trim());
          formData.append('file', document.getElementById('file').files[0]);

          showAlert('Uploading firmware binary to server...', 'info');
          try {{
            const res = await fetch('/upload', {{ method: 'POST', body: formData }});
            const data = await res.json();
            if (res.ok) {{
              showAlert(data.message, 'success');
              setTimeout(() => location.reload(), 900);
            }} else {{
              showAlert(data.detail || 'Upload failed!', 'error');
            }}
          }} catch (err) {{
            showAlert('Network error while uploading firmware.', 'error');
          }}
        }};

        async function triggerOta() {{
          if (!confirm('Dispatch OTA_UPDATE command to ESP32 Central over MQTT?')) return;
          showAlert('Publishing OTA_UPDATE command to MQTT broker...', 'info');
          try {{
            const res = await fetch('/trigger-ota', {{ method: 'POST' }});
            const data = await res.json();
            if (res.ok) {{
              showAlert(data.message, 'success');
              fetchLogs();
            }} else {{
              showAlert(data.detail || 'Failed to dispatch OTA command.', 'error');
            }}
          }} catch (err) {{
            showAlert('Server connection error.', 'error');
          }}
        }}

        async function fetchLogs() {{
          try {{
            const res = await fetch('/status');
            const logs = await res.json();
            const box = document.getElementById('logBox');
            box.innerHTML = logs.map(item => `
              <div class="log-item">
                <div class="log-top">
                  <div class="log-meta">
                    <span class="state-badge ${{item.state}}">${{item.state}}</span>
                    <span class="log-ver">v${{item.version}}</span>
                  </div>
                  <span class="log-time">${{item.time}}</span>
                </div>
                <div class="log-detail">${{item.detail}}</div>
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
        raise HTTPException(status_code=400, detail="Invalid file format: only .bin files are accepted!")

    with open(FIRMWARE_FILE, "wb") as buffer:
        shutil.copyfileobj(file.file, buffer)

    save_meta(version)
    return {"status": "ok", "message": f"Successfully uploaded firmware v{version}!"}


@app.get("/version")
def check_version():
    if not os.path.exists(FIRMWARE_FILE):
        raise HTTPException(status_code=404, detail="firmware.bin not found on server")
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
        raise HTTPException(status_code=404, detail="firmware.bin not found on server")
    return FileResponse(
        path=FIRMWARE_FILE,
        media_type="application/octet-stream",
        filename="firmware.bin",
    )


@app.post("/trigger-ota")
def trigger_ota():
    if not os.path.exists(FIRMWARE_FILE):
        raise HTTPException(status_code=400, detail="Error: No firmware.bin uploaded yet!")
    meta = load_meta()
    ver = meta.get("version", "1.0.0")
    info = mqtt_client.publish(MQTT_CMD_TOPIC, "OTA_UPDATE")
    if info.rc == mqtt.MQTT_ERR_SUCCESS:
        return {"status": "ok", "message": f"Dispatched OTA_UPDATE command (v{ver}) to ESP32!"}
    raise HTTPException(status_code=500, detail="Failed to publish command to Mosquitto Broker!")


if __name__ == "__main__":
    os.chdir(os.path.dirname(os.path.abspath(__file__)))
    uvicorn.run(app, host="0.0.0.0", port=OTA_PORT)
