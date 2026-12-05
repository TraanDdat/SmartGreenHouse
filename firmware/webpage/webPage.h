#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

extern Preferences preferences;
extern WebServer server;
extern String savedSsid;
extern String savedPass;
extern String savedMqtt;
extern const char* AP_SSID;
extern const char* AP_PASS;
extern void handleOtaRollbackCheck();

const char CONFIG_HTML[] = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>ESP32 Central — Smart Green House</title>
  <style>
    :root {
      --bg-dark: #070b14;
      --card-bg: rgba(15, 23, 42, 0.82);
      --input-bg: rgba(2, 6, 23, 0.75);
      --border-color: rgba(51, 65, 85, 0.75);
      --accent-emerald: #10b981;
      --accent-teal: #14b8a6;
      --accent-sky: #38bdf8;
      --text-main: #f1f5f9;
      --text-muted: #94a3b8;
    }

    * {
      box-sizing: border-box;
      margin: 0;
      padding: 0;
    }

    body {
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif;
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

    .container {
      width: 100%;
      max-width: 420px;
    }

    .card {
      background: var(--card-bg);
      backdrop-filter: blur(16px);
      -webkit-backdrop-filter: blur(16px);
      border: 1px solid var(--border-color);
      border-radius: 20px;
      padding: 28px;
      box-shadow: 0 25px 50px -12px rgba(0, 0, 0, 0.65);
    }

    .header {
      display: flex;
      align-items: center;
      gap: 14px;
      padding-bottom: 20px;
      border-bottom: 1px solid rgba(51, 65, 85, 0.55);
      margin-bottom: 22px;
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

    .title-group h2 {
      font-size: 18px;
      font-weight: 700;
      letter-spacing: -0.01em;
      color: #ffffff;
    }

    .subtitle {
      display: flex;
      align-items: center;
      gap: 8px;
      font-size: 12px;
      color: var(--text-muted);
      margin-top: 3px;
    }

    .badge {
      font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, monospace;
      font-size: 10px;
      font-weight: 600;
      padding: 2px 7px;
      border-radius: 999px;
      background: rgba(16, 185, 129, 0.15);
      color: #34d399;
      border: 1px solid rgba(16, 185, 129, 0.35);
    }

    .form-group {
      margin-bottom: 16px;
    }

    label {
      display: flex;
      align-items: center;
      gap: 6px;
      font-size: 12px;
      font-weight: 600;
      text-transform: uppercase;
      letter-spacing: 0.04em;
      color: var(--text-muted);
      margin-bottom: 7px;
    }

    label svg {
      width: 14px;
      height: 14px;
      color: var(--accent-sky);
    }

    .input-wrapper {
      position: relative;
      display: flex;
      align-items: center;
    }

    input {
      width: 100%;
      background: var(--input-bg);
      border: 1px solid var(--border-color);
      border-radius: 12px;
      padding: 11px 14px;
      color: #ffffff;
      font-size: 14px;
      transition: all 0.2s ease;
      outline: none;
    }

    input.mono {
      font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, monospace;
      letter-spacing: 0.02em;
    }

    input::placeholder {
      color: #475569;
    }

    input:focus {
      border-color: var(--accent-emerald);
      box-shadow: 0 0 0 3px rgba(16, 185, 129, 0.18);
    }

    .toggle-pass {
      position: absolute;
      right: 12px;
      background: none;
      border: none;
      color: var(--text-muted);
      cursor: pointer;
      padding: 4px;
      display: flex;
      align-items: center;
      width: auto;
      margin: 0;
    }

    .toggle-pass:hover {
      color: #ffffff;
      background: none;
    }

    .hint {
      font-size: 11px;
      color: #64748b;
      margin-top: 5px;
    }

    .btn-submit {
      width: 100%;
      margin-top: 10px;
      padding: 13px 18px;
      border: none;
      border-radius: 12px;
      background: linear-gradient(135deg, var(--accent-emerald), var(--accent-teal));
      color: #022c22;
      font-size: 14px;
      font-weight: 700;
      cursor: pointer;
      display: flex;
      align-items: center;
      justify-content: center;
      gap: 8px;
      box-shadow: 0 10px 20px -6px rgba(16, 185, 129, 0.4);
      transition: transform 0.15s ease, filter 0.2s ease;
    }

    .btn-submit:hover {
      filter: brightness(1.08);
      transform: translateY(-1px);
    }

    .btn-submit:active {
      transform: translateY(0);
    }

    .footer {
      margin-top: 20px;
      padding-top: 14px;
      border-top: 1px solid rgba(51, 65, 85, 0.55);
      display: flex;
      justify-content: space-between;
      align-items: center;
      font-family: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, monospace;
      font-size: 11px;
      color: #64748b;
    }

    .status-dot {
      display: inline-flex;
      align-items: center;
      gap: 6px;
      color: #34d399;
    }

    .dot {
      width: 7px;
      height: 7px;
      border-radius: 50%;
      background-color: var(--accent-emerald);
      box-shadow: 0 0 8px var(--accent-emerald);
    }
  </style>
</head>
<body>
  <div class="container">
    <div class="card">
      <div class="header">
        <div class="logo-box">
          <svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
            <path d="M7 20h10"/>
            <path d="M10 20c5.5-2.5.8-6.4 3-10"/>
            <path d="M9.5 9.4c1.1.8 1.8 2.2 2.3 3.7-2 .4-3.5.4-4.8-.3-1.2-.6-2.3-1.9-3-4.2 2.8-.5 4.4 0 5.5.8z"/>
            <path d="M14.1 6a7 7 0 0 0-1.1 4c1.9-.1 3.3-.6 4.3-1.4 1-1 1.6-2.3 1.7-4.6-2.7.1-4 1-4.9 2z"/>
          </svg>
        </div>
        <div class="title-group">
          <h2>ESP32 Central Configuration</h2>
          <div class="subtitle">
            <span>Smart Green House</span>
            <span class="badge">AP SETUP</span>
          </div>
        </div>
      </div>

      <form action="/save" method="POST" id="configForm">
        <div class="form-group">
          <label for="ssid">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
              <path d="M5 12.55a11 11 0 0 1 14.08 0"/><path d="M1.42 9a16 16 0 0 1 21.16 0"/>
              <path d="M8.53 16.11a6 6 0 0 1 6.95 0"/><line x1="12" y1="20" x2="12.01" y2="20"/>
            </svg>
            SSID (2.4GHz)
          </label>
          <div class="input-wrapper">
            <input type="text" id="ssid" name="ssid" placeholder="Enter SSID Wi-Fi 2.4GHz..." required autocomplete="off">
          </div>
        </div>

        <div class="form-group">
          <label for="pass">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
              <rect x="3" y="11" width="18" height="11" rx="2" ry="2"/><path d="M7 11V7a5 5 0 0 1 10 0v4"/>
            </svg>
            Wi-Fi Password
          </label>
          <div class="input-wrapper">
            <input type="password" id="pass" name="pass" placeholder="Enter Password Wi-Fi (Empty if only update IP)...">
            <button type="button" class="toggle-pass" onclick="togglePassword()" title="Show/Hide Password">
              <svg id="eyeIcon" width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
                <path d="M1 12s4-8 11-8 11 8 11 8-4 8-11 8-11-8-11-8z"/><circle cx="12" cy="12" r="3"/>
              </svg>
            </button>
          </div>
        </div>

        <div class="form-group">
          <label for="mqtt">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2">
              <rect x="2" y="2" width="20" height="8" rx="2" ry="2"/><rect x="2" y="14" width="20" height="8" rx="2" ry="2"/>
              <line x1="6" y1="6" x2="6.01" y2="6"/><line x1="6" y1="18" x2="6.01" y2="18"/>
            </svg>
            IP PC Mosquitto Broker
          </label>
          <div class="input-wrapper">
            <input type="text" id="mqtt" name="mqtt" class="mono" value="%MQTT_IP%" placeholder="Ví dụ: 192.168.1.100" required>
          </div>
          <div class="hint">IPv4 &amp; MQTT (:1883)</div>
        </div>

        <button type="submit" class="btn-submit" id="submitBtn">
          <svg width="17" height="17" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5">
            <path d="M19 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h11l5 5v11a2 2 0 0 1-2 2z"/>
            <polyline points="17 21 17 13 7 13 7 21"/><polyline points="7 3 7 8 15 8"/>
          </svg>
          <span>Save &amp; Restart</span>
        </button>
      </form>

      <div class="footer">
        <span class="status-dot"><span class="dot"></span>GATEWAY READY</span>
        <span>Smart Green House</span>
      </div>
    </div>
  </div>

  <script>
    function togglePassword() {
      const passInput = document.getElementById('pass');
      passInput.type = passInput.type === 'password' ? 'text' : 'password';
    }

    document.getElementById('configForm').addEventListener('submit', function() {
      const btn = document.getElementById('submitBtn');
      btn.style.opacity = '0.8';
      btn.innerHTML = '<span>Saving&amp; Restart ESP32...</span>';
    });
  </script>
</body>
</html>
)rawliteral";

void startConfigPortal();