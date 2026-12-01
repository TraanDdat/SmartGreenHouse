# SmartGreenHouse
## Set Up Mosquitto Broker On PC
1) Download Mosquitto: https://mosquitto.org/download/ (Version: mosquitto-2.1.4-install-windows-x64.exe)
2) Configuration
Open Power Shell with Administrator and run: Add-Content -Path "C:\Program Files\mosquitto\mosquitto.conf" -Value "`nlistener 1883 0.0.0.0`nallow_anonymous true"
3) Open port 1883 through Windows Firewall
New-NetFirewallRule -DisplayName "MQTT Broker 1883" -Direction Inbound -Protocol TCP -LocalPort 1883 -Action Allow -Profile Any
4) Start and Check
Set-Service -Name mosquitto -StartupType Automatic
Restart-Service -Name mosquitto
netstat -ano | findstr :1883
5) Get PC IP
ip config
6) Show SSID
netsh wlan show interfaces
7) Check listening on 1883 port
netstat -ano | findstr :1883
8) Check message from Broker to Windows
& "C:\Program Files\mosquitto\mosquitto_sub.exe" -h 127.0.0.1 -t "esp/central/sensors" -v

## MQTT Broker To CoreIOT
"C:\toolbase\python\3.12.13.1\python.exe" localhostToCoreIOT.py

## $pyPath = (Get-Command python).Source; New-NetFirewallRule -DisplayName "Allow Python OTA" -Direction Inbound -Program $pyPath -Action Allow -Profile Any

## New-NetFirewallRule -DisplayName "ESP32 OTA Port 8000" -Direction Inbound -LocalPort 8000 -Protocol TCP -Action Allow -Profile Any