#ifndef NODE_WEBPAGE_H
#define NODE_WEBPAGE_H

#include <Arduino.h>

const char NODE_CONFIG_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>ESP32 Sensor Node Configuration — Smart Green House</title>
  <style>
    :root {
      --bg-dark: #070b14;
      --card-bg: rgba(15, 23, 42, 0.85);
      --input-bg: rgba(2, 6, 23, 0.78);
      --border-color: rgba(51, 65, 85, 0.75);
      --accent-emerald: #10b981;
      --accent-teal: #14b8a6;
      --accent-sky: #38bdf8;
      --text-main: #f1f5f9;
      --text-muted: #94a3b8;
    }
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
      background-color: var(--bg-dark);
      background-image:
        radial-gradient(circle at 15% 20%, rgba(16, 185, 129, 0.14), transparent 35%),
        radial-gradient(circle at 85% 80%, rgba(56, 189, 248, 0.12), transparent 35%);
      color: var(--text-main);
      min-height: 100vh;
      display: flex;
      justify-content: center;
      align-items: center;
      padding: 20px;
    }
    .container { width: 100%; max-width: 420px; }
    .card {
      background: var(--card-bg);
      backdrop-filter: blur(16px);
      border: 1px solid var(--border-color);
      border-radius: 20px;
      padding: 28px;
      box-shadow: 0 25px 50px -12px rgba(0, 0, 0, 0.65);
    }
    .header {
      display: flex;
      align-items: center;
      gap: 14px;
      padding-bottom: 18px;
      border-bottom: 1px solid rgba(51, 65, 85, 0.55);
      margin-bottom: 20px;
    }
    .logo-box {
      width: 44px;
      height: 44px;
      border-radius: 12px;
      background: linear-gradient(135deg, rgba(16, 185, 129, 0.2), rgba(20, 184, 166, 0.2));
      border: 1px solid rgba(16, 185, 129, 0.4);
      display: flex;
      align-items: center;
      justify-content: center;
      color: var(--accent-emerald);
      flex-shrink: 0;
    }
    .title-group h2 { font-size: 18px; font-weight: 700; color: #fff; }
    .subtitle { display: flex; align-items: center; gap: 8px; font-size: 12px; color: var(--text-muted); margin-top: 3px; }
    .badge {
      font-family: monospace;
      font-size: 10px;
      font-weight: 600;
      padding: 2px 7px;
      border-radius: 999px;
      background: rgba(56, 189, 248, 0.15);
      color: #38bdf8;
      border: 1px solid rgba(56, 189, 248, 0.35);
    }
    .info-pill {
      background: rgba(2, 6, 23, 0.6);
      border: 1px solid rgba(51, 65, 85, 0.6);
      border-radius: 10px;
      padding: 10px 12px;
      font-family: monospace;
      font-size: 11px;
      color: var(--text-muted);
      margin-bottom: 18px;
      display: flex;
      justify-content: space-between;
    }
    .form-group { margin-bottom: 16px; }
    label {
      display: block;
      font-size: 12px;
      font-weight: 600;
      text-transform: uppercase;
      letter-spacing: 0.04em;
      color: var(--text-muted);
      margin-bottom: 7px;
    }
    input {
      width: 100%;
      background: var(--input-bg);
      border: 1px solid var(--border-color);
      border-radius: 12px;
      padding: 11px 14px;
      color: #fff;
      font-size: 14px;
      outline: none;
      transition: all 0.2s ease;
    }
    input.mono { font-family: monospace; text-transform: uppercase; letter-spacing: 0.05em; }
    input:focus { border-color: var(--accent-emerald); box-shadow: 0 0 0 3px rgba(16, 185, 129, 0.18); }
    .hint { font-size: 11px; color: #64748b; margin-top: 5px; }
    .btn-submit {
      width: 100%;
      margin-top: 8px;
      padding: 13px 18px;
      border: none;
      border-radius: 12px;
      background: linear-gradient(135deg, var(--accent-emerald), var(--accent-teal));
      color: #022c22;
      font-size: 14px;
      font-weight: 700;
      cursor: pointer;
      box-shadow: 0 10px 20px -6px rgba(16, 185, 129, 0.4);
    }
    .btn-submit:hover { filter: brightness(1.08); }
    .footer {
      margin-top: 18px;
      padding-top: 12px;
      border-top: 1px solid rgba(51, 65, 85, 0.55);
      display: flex;
      justify-content: space-between;
      font-family: monospace;
      font-size: 11px;
      color: #64748b;
    }
  </style>
</head>
<body>
  <div class="container">
    <div class="card">
      <div class="header">
        <div class="logo-box">
          <svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
            <path d="M12 2v4"/><path d="m16.2 7.8 2.9-2.9"/><path d="M18 12h4"/>
            <path d="m16.2 16.2 2.9 2.9"/><path d="M12 18v4"/><path d="m4.9 19.1 2.9-2.9"/>
            <path d="M2 12h4"/><path d="m4.9 4.9 2.9 2.9"/><circle cx="12" cy="12" r="4"/>
          </svg>
        </div>
        <div class="title-group">
          <h2>ESP32 Sensor Node</h2>
          <div class="subtitle">
            <span>ESP-NOW Mesh Config</span>
            <span class="badge">NODE SETUP</span>
          </div>
        </div>
      </div>

      <div class="info-pill">
        <span>MAC Sensor Node:</span>
        <strong style="color:#34d399;">%NODE_MAC%</strong>
      </div>

      <form action="/save" method="POST" id="nodeForm">
        <div class="form-group">
          <label for="ssid">Router Wi-Fi SSID</label>
          <input type="text" id="ssid" name="ssid" value="%SAVED_SSID%" placeholder="Ví dụ: Sam-888" required>
          <div class="hint">SSID Wi-Fi Which ESP Central is using</div>
        </div>

        <div class="form-group">
          <label for="mac">Receiver MAC (MAC Of ESP32 Central)</label>
          <input type="text" id="mac" name="mac" class="mono" value="%SAVED_MAC%"
                 pattern="^([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}$"
                 placeholder="10:20:BA:06:55:B0" required>
          <div class="hint">Ex: (XX:XX:XX:XX:XX:XX)</div>
        </div>

        <button type="submit" class="btn-submit" id="saveBtn">Save &amp; Restart</button>
      </form>

      <div class="footer">
        <span>ESP-NOW PROTOCOL</span>
        <span>192.168.4.1</span>
      </div>
    </div>
  </div>
  <script>
    document.getElementById('nodeForm').addEventListener('submit', function() {
      const btn = document.getElementById('saveBtn');
      btn.style.opacity = '0.8';
      btn.textContent = 'Saving into Flash & Restart...';
    });
  </script>
</body>
</html>
)rawliteral";

#endif