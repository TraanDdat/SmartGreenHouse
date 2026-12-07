import React, { useState, useEffect, useRef } from 'react';
import {
  Thermometer,
  Droplets,
  Sprout,
  Cpu,
  Activity,
  Sliders,
  CalendarClock,
  UploadCloud,
  Terminal,
  Wifi,
  WifiOff,
  Power,
  Fan,
  CloudRain,
  Sun,
  Blinds,
  CheckCircle2,
  AlertTriangle,
  RefreshCw,
  Copy,
  Play,
  FileCode,
  ShieldCheck,
  Download,
  Layers,
  Bell,
  Server,
  Radio,
  ArrowUpRight,
  ArrowDownRight,
  ChevronRight,
  X
} from 'lucide-react';

export default function App() {
  // Navigation & Zone State
  const [activeTab, setActiveTab] = useState('overview');
  const [selectedZone, setSelectedZone] = useState('zone-a');
  const [timeRange, setTimeRange] = useState('24H');

  // FastAPI Server Connection & Real Telemetry State
  const [otaServerUrl, setOtaServerUrl] = useState('http://127.0.0.1:8080');
  const [serverConnected, setServerConnected] = useState(false);
  const [telemetryLive, setTelemetryLive] = useState(false);

  // Core 3 Sensors Telemetry State (Air Temp, Air Humidity, Soil Moisture)
  const [telemetry, setTelemetry] = useState({
    temp: 25.4,
    humidity: 68,
    soil: 62,
    soilBeds: [63, 61, 62],
    tempHistory: [24.2, 24.5, 24.8, 25.1, 25.0, 25.3, 25.6, 25.5, 25.2, 25.4, 25.3, 25.4],
    humidityHistory: [65, 66, 67, 68, 69, 68, 67, 68, 70, 69, 68, 68],
    soilHistory: [60, 60, 61, 61, 62, 62, 63, 62, 62, 61, 62, 62],
    updatedAt: new Date().toLocaleTimeString('en-GB')
  });

  // Chart series visibility toggles
  const [visibleSeries, setVisibleSeries] = useState({
    temp: true,
    humidity: true,
    soil: true
  });

  // Actuators State
  const [actuators, setActuators] = useState({
    misting: true,
    fan: true,
    dripPump: false,
    ledGrow: 75,
    shadeScreen: 40,
    autoMode: true
  });

  // Automation Rules State
  const [rules, setRules] = useState([
    {
      id: 1,
      name: 'High Temperature Cooling',
      condition: 'Air Temp > 28.0°C',
      action: 'Enable Exhaust Fan & Misting (3 min)',
      enabled: true
    },
    {
      id: 2,
      name: 'Low Soil Moisture Irrigation',
      condition: 'Soil Moisture < 55%',
      action: 'Start Drip Irrigation Pump until 65%',
      enabled: true
    },
    {
      id: 3,
      name: 'Dry Air VPD Stabilization',
      condition: 'Air Humidity < 58%',
      action: 'Pulse Misting Nozzle (30s / 5m)',
      enabled: true
    },
    {
      id: 4,
      name: 'Nighttime Ventilation Cycle',
      condition: 'Schedule 22:00 - 04:00',
      action: 'Run Convection Fan at Low Duty',
      enabled: false
    }
  ]);

  // MQTT Telemetry & System Logs
  const [mqttLogs, setMqttLogs] = useState([
    {
      id: 1,
      time: new Date().toLocaleTimeString('en-GB'),
      topic: 'esp/central/telemetry',
      payload: '{"temperature": 25.4, "humidity": 68, "soil_moisture": 62}'
    },
    {
      id: 2,
      time: new Date(Date.now() - 3000).toLocaleTimeString('en-GB'),
      topic: 'esp/central/ota_status',
      payload: '{"version": "1.0.0", "state": "ONLINE", "detail": "ESP32 Central connected to broker"}'
    }
  ]);

  // OTA Firmware Management State (Synced with ota_fastAPI_2.py)
  const [firmwareInfo, setFirmwareInfo] = useState({
    version: '1.0.0',
    size: 0,
    sha256: 'N/A',
    exists: false
  });
  const [newVersion, setNewVersion] = useState('');
  const [selectedFile, setSelectedFile] = useState(null);
  const [uploading, setUploading] = useState(false);
  const [otaAlert, setOtaAlert] = useState(null);
  const [showOtaConfirm, setShowOtaConfirm] = useState(false);
  const [otaLogs, setOtaLogs] = useState([
    {
      time: new Date().toLocaleTimeString('en-GB'),
      version: '-',
      state: 'WAITING',
      detail: 'Waiting for telemetry feedback from ESP32 Central...'
    }
  ]);

  const fileInputRef = useRef(null);

  const zones = [
    { id: 'zone-a', name: 'Zone A — Strawberries', crop: 'Fragaria × ananassa', node: 'ESP32-NODE-01' },
    { id: 'zone-b', name: 'Zone B — Hydroponic Greens', crop: 'Lactuca sativa', node: 'ESP32-NODE-02' },
    { id: 'zone-c', name: 'Zone C — Phalaenopsis Orchids', crop: 'Orchidaceae', node: 'ESP32-NODE-03' }
  ];

  const currentZoneObj = zones.find((z) => z.id === selectedZone) || zones[0];

  // Fetch Real Telemetry from FastAPI GET /telemetry (with graceful fallback simulation)
  useEffect(() => {
    let isMounted = true;

    const pollTelemetry = async () => {
      const cleanUrl = otaServerUrl.replace(/\/$/, '');
      try {
        const res = await fetch(`${cleanUrl}/telemetry`, { signal: AbortSignal.timeout(1800) });
        if (res.ok) {
          const data = await res.json();
          if (!isMounted) return;
          setServerConnected(true);

          if (data.online) {
            setTelemetryLive(true);
            const tVal = Number(parseFloat(data.temperature).toFixed(1));
            const hVal = Math.round(Number(data.humidity));
            const sVal = Math.round(Number(data.soil_moisture));
            const beds = Array.isArray(data.soil_beds) && data.soil_beds.length === 3
              ? data.soil_beds.map((v) => Math.round(Number(v)))
              : [sVal, sVal, sVal];
            const stamp = data.updated_at || new Date().toLocaleTimeString('en-GB');

            setTelemetry((prev) => ({
              temp: tVal,
              humidity: hVal,
              soil: sVal,
              soilBeds: beds,
              tempHistory: [...prev.tempHistory.slice(1), tVal],
              humidityHistory: [...prev.humidityHistory.slice(1), hVal],
              soilHistory: [...prev.soilHistory.slice(1), sVal],
              updatedAt: stamp
            }));

            setMqttLogs((prev) => [
              {
                id: Date.now(),
                time: stamp,
                topic: 'esp/central/telemetry',
                payload: JSON.stringify({
                  temperature: tVal,
                  humidity: hVal,
                  soil_moisture: sVal
                })
              },
              ...prev.slice(0, 24)
            ]);
            return;
          }
        }
      } catch (err) {
        if (isMounted) {
          setServerConnected(false);
          setTelemetryLive(false);
        }
      }

      // Fallback live simulation when FastAPI /telemetry is offline or waiting for ESP32
      if (!isMounted) return;
      setTelemetryLive(false);
      setTelemetry((prev) => {
        const deltaT = (Math.random() - 0.48) * 0.3;
        const nextT = Number(Math.min(34, Math.max(18, prev.temp + deltaT)).toFixed(1));
        const nextH = Math.min(92, Math.max(45, Math.round(prev.humidity + (Math.random() - 0.5) * 2)));
        const nextS = Math.min(85, Math.max(40, Math.round(prev.soil + (Math.random() - 0.5) * 1.5)));
        const nowStr = new Date().toLocaleTimeString('en-GB');

        setMqttLogs((logs) => [
          {
            id: Date.now(),
            time: nowStr,
            topic: 'esp/central/telemetry [SIM]',
            payload: JSON.stringify({
              temperature: nextT,
              humidity: nextH,
              soil_moisture: nextS
            })
          },
          ...logs.slice(0, 24)
        ]);

        return {
          temp: nextT,
          humidity: nextH,
          soil: nextS,
          soilBeds: [
            Math.min(90, Math.max(35, nextS + 1)),
            Math.min(90, Math.max(35, nextS - 1)),
            nextS
          ],
          tempHistory: [...prev.tempHistory.slice(1), nextT],
          humidityHistory: [...prev.humidityHistory.slice(1), nextH],
          soilHistory: [...prev.soilHistory.slice(1), nextS],
          updatedAt: nowStr
        };
      });
    };

    pollTelemetry();
    const interval = setInterval(pollTelemetry, 2500);
    return () => {
      isMounted = false;
      clearInterval(interval);
    };
  }, [otaServerUrl]);

  // Poll OTA Firmware Metadata (/version) & Live OTA Logs (/status)
  const fetchOtaData = async () => {
    const cleanUrl = otaServerUrl.replace(/\/$/, '');
    try {
      const [verRes, statusRes] = await Promise.all([
        fetch(`${cleanUrl}/version`, { signal: AbortSignal.timeout(1800) }),
        fetch(`${cleanUrl}/status`, { signal: AbortSignal.timeout(1800) })
      ]);

      setServerConnected(true);

      if (verRes.ok) {
        const verData = await verRes.json();
        setFirmwareInfo({
          version: verData.version || '1.0.0',
          size: verData.size || 0,
          sha256: verData.sha256 || 'N/A',
          exists: true
        });
      } else if (verRes.status === 404) {
        setFirmwareInfo((prev) => ({ ...prev, exists: false, sha256: 'N/A', size: 0 }));
      }

      if (statusRes.ok) {
        const logsData = await statusRes.json();
        if (Array.isArray(logsData) && logsData.length > 0) {
          setOtaLogs(logsData);
        }
      }
    } catch (err) {
      setServerConnected(false);
    }
  };

  useEffect(() => {
    fetchOtaData();
    const timer = setInterval(fetchOtaData, 2000);
    return () => clearInterval(timer);
  }, [otaServerUrl]);

  // Upload .bin Firmware to FastAPI POST /upload
  const handleFirmwareUpload = async (e) => {
    e.preventDefault();
    if (!newVersion.trim() || !selectedFile) {
      setOtaAlert({ type: 'error', text: 'Please enter a version number and select a .bin file.' });
      return;
    }
    if (!selectedFile.name.endsWith('.bin')) {
      setOtaAlert({ type: 'error', text: 'Invalid file format: only .bin files are accepted!' });
      return;
    }

    setUploading(true);
    setOtaAlert({ type: 'info', text: 'Uploading firmware binary to FastAPI server...' });

    const cleanUrl = otaServerUrl.replace(/\/$/, '');
    const formData = new FormData();
    formData.append('version', newVersion.trim());
    formData.append('file', selectedFile);

    try {
      const res = await fetch(`${cleanUrl}/upload`, {
        method: 'POST',
        body: formData
      });
      const data = await res.json();
      if (res.ok) {
        setOtaAlert({ type: 'success', text: data.message || `Uploaded firmware v${newVersion.trim()}!` });
        setNewVersion('');
        setSelectedFile(null);
        if (fileInputRef.current) fileInputRef.current.value = '';
        fetchOtaData();
      } else {
        setOtaAlert({ type: 'error', text: data.detail || 'Upload failed!' });
      }
    } catch (err) {
      // Offline Demo Fallback
      setFirmwareInfo({
        version: newVersion.trim(),
        size: selectedFile.size,
        sha256: 'e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855',
        exists: true
      });
      setOtaAlert({
        type: 'success',
        text: `[Demo Mode] Staged firmware v${newVersion.trim()} (${(selectedFile.size / 1024).toFixed(1)} KB).`
      });
      setNewVersion('');
      setSelectedFile(null);
    } finally {
      setUploading(false);
    }
  };

  // Trigger OTA_UPDATE via FastAPI POST /trigger-ota
  const handleTriggerOta = async () => {
    setShowOtaConfirm(false);
    setOtaAlert({ type: 'info', text: 'Dispatching OTA_UPDATE command over MQTT...' });
    const cleanUrl = otaServerUrl.replace(/\/$/, '');

    try {
      const res = await fetch(`${cleanUrl}/trigger-ota`, { method: 'POST' });
      const data = await res.json();
      if (res.ok) {
        setOtaAlert({ type: 'success', text: data.message || 'Dispatched OTA_UPDATE command!' });
        fetchOtaData();
      } else {
        setOtaAlert({ type: 'error', text: data.detail || 'Failed to trigger OTA update.' });
      }
    } catch (err) {
      setOtaAlert({
        type: 'error',
        text: 'Cannot reach FastAPI Server. Start ota_fastAPI_2.py or use Simulate OTA.'
      });
    }
  };

  // Simulate 4-Step OTA Rollout for Testing
  const runOtaSimulation = () => {
    const ver = firmwareInfo.version || '1.0.2';
    const steps = [
      { state: 'DOWNLOADING', detail: `ESP32 Central downloading firmware.bin (v${ver}) via HTTP...` },
      { state: 'FLASHED', detail: 'SHA-256 verified. Writing partition ota_1 complete (100%).' },
      { state: 'VERIFIED', detail: `Rebooted cleanly into firmware v${ver}. Reporting healthy.` }
    ];

    setOtaAlert({ type: 'info', text: `Running simulated OTA sequence for v${ver}...` });
    steps.forEach((step, idx) => {
      setTimeout(() => {
        setOtaLogs((prev) => [
          {
            time: new Date().toLocaleTimeString('en-GB'),
            version: ver,
            state: step.state,
            detail: step.detail
          },
          ...prev.slice(0, 19)
        ]);
        if (idx === steps.length - 1) {
          setOtaAlert({ type: 'success', text: `Simulated OTA rollout to v${ver} completed!` });
        }
      }, (idx + 1) * 1400);
    });
  };

  // Toggle Actuator & Optionally Publish Control Command
  const toggleActuator = (key) => {
    setActuators((prev) => {
      const nextVal = !prev[key];
      const nowStr = new Date().toLocaleTimeString('en-GB');
      setMqttLogs((logs) => [
        {
          id: Date.now(),
          time: nowStr,
          topic: 'esp/central/control',
          payload: JSON.stringify({ actuator: key, state: nextVal ? 'ON' : 'OFF' })
        },
        ...logs.slice(0, 24)
      ]);
      return { ...prev, [key]: nextVal };
    });
  };

  // Computed Vapor Pressure Deficit (VPD in kPa) from Air Temp & Air Humidity
  const svp = 0.61078 * Math.exp((17.27 * telemetry.temp) / (telemetry.temp + 237.3));
  const vpd = (svp * (1 - telemetry.humidity / 100)).toFixed(2);

  // SVG Sparkline helper
  const renderSparkline = (values, color = '#10b981') => {
    const min = Math.min(...values) - 0.5;
    const max = Math.max(...values) + 0.5;
    const width = 140;
    const height = 42;
    const points = values
      .map((val, i) => {
        const x = (i / (values.length - 1)) * width;
        const y = height - ((val - min) / (max - min || 1)) * height;
        return `${x},${y}`;
      })
      .join(' ');

    return (
      <svg width={width} height={height} className="overflow-visible">
        <polyline
          fill="none"
          stroke={color}
          strokeWidth="2.2"
          strokeLinecap="round"
          strokeLinejoin="round"
          points={points}
        />
      </svg>
    );
  };

  // Interactive 3-Sensor Multi-Line Chart SVG
  const renderMultiLineChart = () => {
    const w = 680;
    const h = 210;
    const padX = 32;
    const padY = 20;
    const innerW = w - padX * 2;
    const innerH = h - padY * 2;

    const getPoints = (arr, minVal, maxVal) =>
      arr
        .map((val, i) => {
          const x = padX + (i / (arr.length - 1)) * innerW;
          const y = padY + innerH - ((val - minVal) / (maxVal - minVal)) * innerH;
          return `${x},${y}`;
        })
        .join(' ');

    const timeLabels = ['-55m', '-50m', '-45m', '-40m', '-35m', '-30m', '-25m', '-20m', '-15m', '-10m', '-5m', 'Now'];

    return (
      <svg viewBox={`0 0 ${w} ${h}`} className="w-full h-56 overflow-visible">
        {/* Horizontal Grid Lines */}
        {[0, 0.25, 0.5, 0.75, 1].map((ratio, idx) => {
          const y = padY + ratio * innerH;
          return (
            <g key={idx}>
              <line
                x1={padX}
                y1={y}
                x2={w - padX}
                y2={y}
                stroke="rgba(148, 163, 184, 0.12)"
                strokeDasharray="4 4"
              />
              <text x={4} y={y + 4} fill="#64748b" fontSize="10" fontFamily="monospace">
                {Math.round(100 - ratio * 100)}%
              </text>
            </g>
          );
        })}

        {/* Air Temperature Line (Scaled 15°C - 40°C) */}
        {visibleSeries.temp && (
          <polyline
            fill="none"
            stroke="#f59e0b"
            strokeWidth="2.5"
            strokeLinecap="round"
            strokeLinejoin="round"
            points={getPoints(telemetry.tempHistory, 15, 40)}
          />
        )}

        {/* Air Humidity Line (0% - 100%) */}
        {visibleSeries.humidity && (
          <polyline
            fill="none"
            stroke="#38bdf8"
            strokeWidth="2.5"
            strokeLinecap="round"
            strokeLinejoin="round"
            points={getPoints(telemetry.humidityHistory, 0, 100)}
          />
        )}

        {/* Soil Moisture Line (0% - 100%) */}
        {visibleSeries.soil && (
          <polyline
            fill="none"
            stroke="#10b981"
            strokeWidth="2.5"
            strokeLinecap="round"
            strokeLinejoin="round"
            points={getPoints(telemetry.soilHistory, 0, 100)}
          />
        )}

        {/* X-Axis Timestamps */}
        {timeLabels.map((lbl, i) => {
          const x = padX + (i / (timeLabels.length - 1)) * innerW;
          return (
            <text
              key={lbl}
              x={x}
              y={h - 2}
              textAnchor="middle"
              fill="#64748b"
              fontSize="10"
              fontFamily="monospace"
            >
              {lbl}
            </text>
          );
        })}
      </svg>
    );
  };

  const getBadgeStyle = (state) => {
    switch (state) {
      case 'VERIFIED':
      case 'ONLINE':
        return 'bg-emerald-500/15 text-emerald-400 border-emerald-500/30';
      case 'DOWNLOADING':
      case 'FLASHED':
        return 'bg-sky-500/15 text-sky-400 border-sky-500/30';
      case 'ROLLBACK':
      case 'ERROR':
        return 'bg-rose-500/15 text-rose-400 border-rose-500/30';
      default:
        return 'bg-slate-500/15 text-slate-300 border-slate-500/30';
    }
  };

  const navItems = [
    { id: 'overview', label: 'Overview', icon: Activity },
    { id: 'sensors', label: 'Live Telemetry', icon: Thermometer },
    { id: 'controls', label: 'Actuator Controls', icon: Sliders },
    { id: 'automation', label: 'Edge Automation', icon: CalendarClock },
    { id: 'ota', label: 'OTA Firmware', icon: UploadCloud, badge: 'LIVE' },
    { id: 'logs', label: 'MQTT Stream', icon: Terminal }
  ];

  return (
    <div className="min-h-screen bg-[#070b14] text-slate-100 flex flex-col lg:flex-row font-sans selection:bg-emerald-500/30">
      {/* Sidebar Navigation */}
      <aside className="w-full lg:w-68 bg-slate-900/70 backdrop-blur-xl border-b lg:border-b-0 lg:border-r border-slate-800/80 p-5 flex flex-col justify-between shrink-0">
        <div>
          {/* Brand Logo */}
          <div className="flex items-center gap-3 pb-6 border-b border-slate-800/80">
            <div className="w-10 h-10 rounded-xl bg-gradient-to-br from-emerald-500/20 to-teal-500/20 border border-emerald-500/40 flex items-center justify-center text-emerald-400 shadow-lg shadow-emerald-500/10">
              <Sprout className="w-5 h-5" />
            </div>
            <div>
              <div className="flex items-center gap-2">
                <span className="font-bold tracking-tight text-white">CoreIOT</span>
                <span className="text-[10px] font-mono px-1.5 py-0.5 rounded bg-emerald-500/15 text-emerald-400 border border-emerald-500/30">
                  v2.4
                </span>
              </div>
              <p className="text-xs text-slate-400">Smart Green House</p>
            </div>
          </div>

          {/* Zone Selector */}
          <div className="mt-5">
            <label className="text-[11px] font-semibold uppercase tracking-wider text-slate-500 block mb-2">
              Cultivation Zone
            </label>
            <select
              value={selectedZone}
              onChange={(e) => setSelectedZone(e.target.value)}
              className="w-full bg-slate-950/80 border border-slate-800 rounded-xl px-3 py-2.5 text-sm text-slate-200 focus:outline-none focus:border-emerald-500 transition"
            >
              {zones.map((z) => (
                <option key={z.id} value={z.id}>
                  {z.name}
                </option>
              ))}
            </select>
          </div>

          {/* Menu Items */}
          <nav className="mt-6 space-y-1.5">
            {navItems.map((item) => {
              const Icon = item.icon;
              const isActive = activeTab === item.id;
              return (
                <button
                  key={item.id}
                  onClick={() => setActiveTab(item.id)}
                  className={`w-full flex items-center justify-between px-3.5 py-2.5 rounded-xl text-sm font-medium transition-all ${
                    isActive
                      ? 'bg-emerald-500/15 text-emerald-300 border border-emerald-500/30 shadow-sm'
                      : 'text-slate-400 hover:text-slate-200 hover:bg-slate-800/50 border border-transparent'
                  }`}
                >
                  <span className="flex items-center gap-3">
                    <Icon className={`w-4 h-4 ${isActive ? 'text-emerald-400' : 'text-slate-500'}`} />
                    {item.label}
                  </span>
                  {item.badge && (
                    <span className="text-[10px] font-mono font-semibold px-1.5 py-0.5 rounded bg-sky-500/20 text-sky-300 border border-sky-500/30">
                      {item.badge}
                    </span>
                  )}
                </button>
              );
            })}
          </nav>
        </div>

        {/* Bottom Gateway Connection Card */}
        <div className="mt-6 pt-5 border-t border-slate-800/80 space-y-3">
          <div className="bg-slate-950/70 border border-slate-800/80 rounded-xl p-3.5">
            <div className="flex items-center justify-between text-xs">
              <span className="text-slate-400 flex items-center gap-1.5">
                <Cpu className="w-3.5 h-3.5 text-emerald-400" />
                {currentZoneObj.node}
              </span>
              <span
                className={`inline-flex items-center gap-1 font-mono text-[11px] ${
                  telemetryLive ? 'text-emerald-400' : 'text-amber-400'
                }`}
              >
                <span
                  className={`w-2 h-2 rounded-full ${
                    telemetryLive ? 'bg-emerald-400 animate-pulse' : 'bg-amber-400'
                  }`}
                />
                {telemetryLive ? 'MQTT LIVE' : 'SIMULATED'}
              </span>
            </div>
            <div className="mt-2 text-[11px] font-mono text-slate-500 truncate">
              FastAPI: {serverConnected ? 'Connected (:8080)' : 'Offline (Fallback)'}
            </div>
          </div>
        </div>
      </aside>

      {/* Main Content Area */}
      <main className="flex-1 p-5 lg:p-8 overflow-y-auto space-y-6">
        {/* Top Bar */}
        <header className="flex flex-col sm:flex-row sm:items-center justify-between gap-4 bg-slate-900/60 backdrop-blur-md border border-slate-800/80 rounded-2xl px-6 py-4">
          <div>
            <div className="flex items-center gap-2.5">
              <h1 className="text-xl font-bold text-white tracking-tight">{currentZoneObj.name}</h1>
              <span className="text-xs font-mono px-2.5 py-0.5 rounded-full bg-slate-800 text-slate-300 border border-slate-700">
                {currentZoneObj.crop}
              </span>
            </div>
            <p className="text-xs text-slate-400 mt-1">
              Last Telemetry Sync: <span className="font-mono text-slate-300">{telemetry.updatedAt}</span> •{' '}
              {telemetryLive ? (
                <span className="text-emerald-400">Streaming live from FastAPI /telemetry</span>
              ) : (
                <span className="text-amber-400">Running local simulation (waiting for ESP32 telemetry)</span>
              )}
            </p>
          </div>

          <div className="flex items-center gap-3">
            <div
              className={`flex items-center gap-2 px-3 py-1.5 rounded-xl border text-xs font-medium ${
                serverConnected
                  ? 'bg-emerald-500/10 border-emerald-500/30 text-emerald-300'
                  : 'bg-slate-800/80 border-slate-700 text-slate-400'
              }`}
            >
              {serverConnected ? <Wifi className="w-3.5 h-3.5" /> : <WifiOff className="w-3.5 h-3.5" />}
              <span>{serverConnected ? 'FastAPI Online' : 'FastAPI Offline'}</span>
            </div>
            <button
              onClick={() => setActiveTab('ota')}
              className="flex items-center gap-2 px-3.5 py-1.5 rounded-xl bg-sky-500/15 hover:bg-sky-500/25 border border-sky-500/30 text-sky-300 text-xs font-semibold transition"
            >
              <UploadCloud className="w-3.5 h-3.5" />
              <span>OTA v{firmwareInfo.version}</span>
            </button>
          </div>
        </header>

        {/* OVERVIEW TAB */}
        {activeTab === 'overview' && (
          <>
            {/* 3 Core Environmental Sensor Cards */}
            <section className="grid grid-cols-1 md:grid-cols-3 gap-5">
              {/* Card 1: Air Temperature */}
              <div className="bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-5 flex flex-col justify-between hover:border-amber-500/30 transition">
                <div className="flex items-start justify-between">
                  <div>
                    <span className="text-xs font-semibold uppercase tracking-wider text-slate-400">
                      Air Temperature
                    </span>
                    <div className="flex items-baseline gap-2 mt-2">
                      <span className="text-3xl font-bold font-mono text-white">
                        {telemetry.temp.toFixed(1)}
                      </span>
                      <span className="text-sm font-medium text-amber-400">°C</span>
                    </div>
                  </div>
                  <div className="w-10 h-10 rounded-xl bg-amber-500/15 border border-amber-500/30 flex items-center justify-center text-amber-400">
                    <Thermometer className="w-5 h-5" />
                  </div>
                </div>

                <div className="mt-4 flex items-end justify-between">
                  <div>
                    <span className="inline-flex items-center gap-1 text-xs text-emerald-400 font-medium">
                      <ArrowUpRight className="w-3.5 h-3.5" /> Optimal (22–28°C)
                    </span>
                    <p className="text-[11px] text-slate-500 mt-0.5">Sensor: SHT31-D #1</p>
                  </div>
                  {renderSparkline(telemetry.tempHistory, '#f59e0b')}
                </div>
              </div>

              {/* Card 2: Air Humidity */}
              <div className="bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-5 flex flex-col justify-between hover:border-sky-500/30 transition">
                <div className="flex items-start justify-between">
                  <div>
                    <span className="text-xs font-semibold uppercase tracking-wider text-slate-400">
                      Air Humidity
                    </span>
                    <div className="flex items-baseline gap-2 mt-2">
                      <span className="text-3xl font-bold font-mono text-white">{telemetry.humidity}</span>
                      <span className="text-sm font-medium text-sky-400">% RH</span>
                    </div>
                  </div>
                  <div className="w-10 h-10 rounded-xl bg-sky-500/15 border border-sky-500/30 flex items-center justify-center text-sky-400">
                    <Droplets className="w-5 h-5" />
                  </div>
                </div>

                <div className="mt-4 space-y-2">
                  <div className="flex justify-between text-xs">
                    <span className="text-slate-400">
                      VPD: <strong className="text-sky-300 font-mono">{vpd} kPa</strong>
                    </span>
                    <span className="text-emerald-400 font-medium">Target: 60–75%</span>
                  </div>
                  <div className="w-full h-2 bg-slate-800 rounded-full overflow-hidden">
                    <div
                      className="h-full bg-gradient-to-r from-sky-500 to-cyan-400 rounded-full transition-all duration-500"
                      style={{ width: `${telemetry.humidity}%` }}
                    />
                  </div>
                </div>
              </div>

              {/* Card 3: Soil Moisture */}
              <div className="bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-5 flex flex-col justify-between hover:border-emerald-500/30 transition">
                <div className="flex items-start justify-between">
                  <div>
                    <span className="text-xs font-semibold uppercase tracking-wider text-slate-400">
                      Soil Moisture
                    </span>
                    <div className="flex items-baseline gap-2 mt-2">
                      <span className="text-3xl font-bold font-mono text-white">{telemetry.soil}</span>
                      <span className="text-sm font-medium text-emerald-400">% VWC</span>
                    </div>
                  </div>
                  <div className="w-10 h-10 rounded-xl bg-emerald-500/15 border border-emerald-500/30 flex items-center justify-center text-emerald-400">
                    <Sprout className="w-5 h-5" />
                  </div>
                </div>

                <div className="mt-4 grid grid-cols-3 gap-2">
                  {telemetry.soilBeds.map((bedVal, idx) => (
                    <div key={idx} className="bg-slate-950/70 border border-slate-800/80 rounded-lg p-2">
                      <div className="flex justify-between text-[10px] text-slate-400">
                        <span>Bed {idx + 1}</span>
                        <span className="font-mono text-emerald-400">{bedVal}%</span>
                      </div>
                      <div className="w-full h-1.5 bg-slate-800 rounded-full mt-1.5 overflow-hidden">
                        <div
                          className="h-full bg-emerald-500 rounded-full transition-all duration-500"
                          style={{ width: `${bedVal}%` }}
                        />
                      </div>
                    </div>
                  ))}
                </div>
              </div>
            </section>

            {/* Middle Row: 3-Sensor Trend Chart & Quick OTA Status Card */}
            <section className="grid grid-cols-1 xl:grid-cols-3 gap-5">
              {/* 3-Sensor Telemetry Chart */}
              <div className="xl:col-span-2 bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-5">
                <div className="flex flex-wrap items-center justify-between gap-3 mb-4">
                  <div>
                    <h2 className="text-base font-semibold text-white">Microclimate Telemetry Trends</h2>
                    <p className="text-xs text-slate-400">
                      Real-time comparison across Air Temp, Air Humidity &amp; Soil Moisture
                    </p>
                  </div>

                  <div className="flex flex-wrap items-center gap-2">
                    <button
                      onClick={() => setVisibleSeries((s) => ({ ...s, temp: !s.temp }))}
                      className={`px-2.5 py-1 rounded-lg text-xs font-medium border transition ${
                        visibleSeries.temp
                          ? 'bg-amber-500/15 border-amber-500/40 text-amber-300'
                          : 'bg-slate-800/60 border-slate-700 text-slate-500'
                      }`}
                    >
                      ● Air Temp
                    </button>
                    <button
                      onClick={() => setVisibleSeries((s) => ({ ...s, humidity: !s.humidity }))}
                      className={`px-2.5 py-1 rounded-lg text-xs font-medium border transition ${
                        visibleSeries.humidity
                          ? 'bg-sky-500/15 border-sky-500/40 text-sky-300'
                          : 'bg-slate-800/60 border-slate-700 text-slate-500'
                      }`}
                    >
                      ● Air Humidity
                    </button>
                    <button
                      onClick={() => setVisibleSeries((s) => ({ ...s, soil: !s.soil }))}
                      className={`px-2.5 py-1 rounded-lg text-xs font-medium border transition ${
                        visibleSeries.soil
                          ? 'bg-emerald-500/15 border-emerald-500/40 text-emerald-300'
                          : 'bg-slate-800/60 border-slate-700 text-slate-500'
                      }`}
                    >
                      ● Soil Moisture
                    </button>
                  </div>
                </div>

                {renderMultiLineChart()}
              </div>

              {/* Quick OTA Firmware Summary Card */}
              <div className="bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-5 flex flex-col justify-between">
                <div>
                  <div className="flex items-center justify-between">
                    <span className="text-xs font-semibold uppercase tracking-wider text-slate-400">
                      ESP32 Central OTA
                    </span>
                    <span
                      className={`text-[10px] font-mono px-2 py-0.5 rounded border ${
                        serverConnected
                          ? 'bg-emerald-500/15 text-emerald-400 border-emerald-500/30'
                          : 'bg-amber-500/15 text-amber-400 border-amber-500/30'
                      }`}
                    >
                      {serverConnected ? 'FASTAPI READY' : 'OFFLINE'}
                    </span>
                  </div>

                  <div className="mt-4 bg-slate-950/70 border border-slate-800/80 rounded-xl p-4 space-y-2.5">
                    <div className="flex justify-between text-xs">
                      <span className="text-slate-400">Active Binary</span>
                      <span className="font-mono font-semibold text-sky-400">v{firmwareInfo.version}</span>
                    </div>
                    <div className="flex justify-between text-xs">
                      <span className="text-slate-400">Latest State</span>
                      <span
                        className={`text-[10px] font-mono px-2 py-0.5 rounded border ${getBadgeStyle(
                          otaLogs[0]?.state
                        )}`}
                      >
                        {otaLogs[0]?.state || 'WAITING'}
                      </span>
                    </div>
                    <p className="text-xs text-slate-400 pt-1 border-t border-slate-800/80 line-clamp-2">
                      {otaLogs[0]?.detail}
                    </p>
                  </div>
                </div>

                <button
                  onClick={() => setActiveTab('ota')}
                  className="mt-4 w-full py-2.5 px-4 rounded-xl bg-gradient-to-r from-emerald-500 to-teal-500 hover:from-emerald-400 hover:to-teal-400 text-slate-950 font-semibold text-sm flex items-center justify-center gap-2 transition"
                >
                  <UploadCloud className="w-4 h-4" />
                  Open OTA Firmware Manager
                </button>
              </div>
            </section>

            {/* Bottom Row: Actuator Quick Controls & Live MQTT Stream */}
            <section className="grid grid-cols-1 xl:grid-cols-2 gap-5">
              {/* Quick Actuators */}
              <div className="bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-5">
                <div className="flex items-center justify-between mb-4">
                  <h2 className="text-base font-semibold text-white">Greenhouse Actuators</h2>
                  <button
                    onClick={() => toggleActuator('autoMode')}
                    className={`px-3 py-1 rounded-full text-xs font-semibold border transition ${
                      actuators.autoMode
                        ? 'bg-emerald-500/15 border-emerald-500/40 text-emerald-300'
                        : 'bg-slate-800 border-slate-700 text-slate-400'
                    }`}
                  >
                    {actuators.autoMode ? 'Edge AI Auto: ON' : 'Manual Mode'}
                  </button>
                </div>

                <div className="grid grid-cols-1 sm:grid-cols-3 gap-3">
                  {[
                    {
                      key: 'misting',
                      label: 'Misting Nozzle',
                      sub: 'Air Humidity',
                      icon: CloudRain,
                      activeColor: 'text-sky-400 bg-sky-500/15 border-sky-500/30'
                    },
                    {
                      key: 'fan',
                      label: 'Exhaust Fan',
                      sub: 'Air Temp',
                      icon: Fan,
                      activeColor: 'text-amber-400 bg-amber-500/15 border-amber-500/30'
                    },
                    {
                      key: 'dripPump',
                      label: 'Drip Irrigation',
                      sub: 'Soil Moisture',
                      icon: Droplets,
                      activeColor: 'text-emerald-400 bg-emerald-500/15 border-emerald-500/30'
                    }
                  ].map((item) => {
                    const Icon = item.icon;
                    const isOn = actuators[item.key];
                    return (
                      <div
                        key={item.key}
                        onClick={() => toggleActuator(item.key)}
                        className={`cursor-pointer rounded-xl p-4 border transition-all ${
                          isOn
                            ? 'bg-slate-800/80 border-slate-700 shadow-md'
                            : 'bg-slate-950/60 border-slate-800/80 opacity-75 hover:opacity-100'
                        }`}
                      >
                        <div className="flex items-center justify-between">
                          <div
                            className={`w-9 h-9 rounded-lg border flex items-center justify-center ${
                              isOn ? item.activeColor : 'bg-slate-900 border-slate-800 text-slate-500'
                            }`}
                          >
                            <Icon className="w-4 h-4" />
                          </div>
                          <span
                            className={`text-[11px] font-mono font-bold px-2 py-0.5 rounded ${
                              isOn ? 'bg-emerald-500/20 text-emerald-300' : 'bg-slate-800 text-slate-500'
                            }`}
                          >
                            {isOn ? 'ON' : 'OFF'}
                          </span>
                        </div>
                        <div className="mt-3">
                          <div className="text-sm font-semibold text-white">{item.label}</div>
                          <div className="text-[11px] text-slate-400">Linked: {item.sub}</div>
                        </div>
                      </div>
                    );
                  })}
                </div>
              </div>

              {/* Live MQTT Log Feed */}
              <div className="bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-5 flex flex-col">
                <div className="flex items-center justify-between mb-3">
                  <h2 className="text-base font-semibold text-white flex items-center gap-2">
                    <Radio className="w-4 h-4 text-emerald-400 animate-pulse" />
                    Live MQTT Stream
                  </h2>
                  <span className="text-[11px] font-mono text-slate-400">esp/central/#</span>
                </div>

                <div className="bg-slate-950/80 border border-slate-800/80 rounded-xl p-3 h-40 overflow-y-auto space-y-2 font-mono text-xs">
                  {mqttLogs.slice(0, 6).map((log) => (
                    <div key={log.id} className="border-b border-slate-800/60 pb-1.5 last:border-0">
                      <div className="flex justify-between text-[11px]">
                        <span className="text-emerald-400">{log.topic}</span>
                        <span className="text-slate-500">{log.time}</span>
                      </div>
                      <div className="text-slate-300 truncate mt-0.5">{log.payload}</div>
                    </div>
                  ))}
                </div>
              </div>
            </section>
          </>
        )}

        {/* LIVE TELEMETRY TAB */}
        {activeTab === 'sensors' && (
          <section className="bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-6 space-y-5">
            <div className="flex flex-wrap items-center justify-between gap-4">
              <div>
                <h2 className="text-lg font-bold text-white">Active Field Sensor Nodes (3 Core Metrics)</h2>
                <p className="text-xs text-slate-400 mt-0.5">
                  Hardware telemetry mapped from FastAPI endpoint <code className="text-emerald-400">GET /telemetry</code>
                </p>
              </div>
              <span className="text-xs font-mono px-3 py-1.5 rounded-xl bg-slate-950 border border-slate-800 text-slate-300">
                Poll Interval: 2.5s
              </span>
            </div>

            <div className="overflow-x-auto">
              <table className="w-full text-left border-collapse">
                <thead>
                  <tr className="border-b border-slate-800 text-xs uppercase text-slate-400">
                    <th className="py-3 px-4">Sensor ID</th>
                    <th className="py-3 px-4">Parameter</th>
                    <th className="py-3 px-4">Current Reading</th>
                    <th className="py-3 px-4">Safe Threshold</th>
                    <th className="py-3 px-4">Signal / Link</th>
                    <th className="py-3 px-4">Status</th>
                  </tr>
                </thead>
                <tbody className="divide-y divide-slate-800/60 text-sm">
                  <tr>
                    <td className="py-3.5 px-4 font-mono text-xs text-slate-300">SHT31-AIR-01</td>
                    <td className="py-3.5 px-4 font-medium text-white">Air Temperature</td>
                    <td className="py-3.5 px-4 font-mono font-bold text-amber-400">{telemetry.temp.toFixed(1)} °C</td>
                    <td className="py-3.5 px-4 text-slate-400">18.0°C – 28.0°C</td>
                    <td className="py-3.5 px-4 font-mono text-xs text-slate-400">-62 dBm (RS485)</td>
                    <td className="py-3.5 px-4">
                      <span className="px-2.5 py-0.5 rounded-full text-xs bg-emerald-500/15 text-emerald-400 border border-emerald-500/30">
                        Optimal
                      </span>
                    </td>
                  </tr>
                  <tr>
                    <td className="py-3.5 px-4 font-mono text-xs text-slate-300">SHT31-AIR-01</td>
                    <td className="py-3.5 px-4 font-medium text-white">Air Humidity</td>
                    <td className="py-3.5 px-4 font-mono font-bold text-sky-400">{telemetry.humidity} % RH</td>
                    <td className="py-3.5 px-4 text-slate-400">55% – 80%</td>
                    <td className="py-3.5 px-4 font-mono text-xs text-slate-400">-62 dBm (RS485)</td>
                    <td className="py-3.5 px-4">
                      <span className="px-2.5 py-0.5 rounded-full text-xs bg-emerald-500/15 text-emerald-400 border border-emerald-500/30">
                        Optimal
                      </span>
                    </td>
                  </tr>
                  {telemetry.soilBeds.map((val, idx) => (
                    <tr key={idx}>
                      <td className="py-3.5 px-4 font-mono text-xs text-slate-300">CAP-SOIL-0{idx + 1}</td>
                      <td className="py-3.5 px-4 font-medium text-white">Soil Moisture (Bed {idx + 1})</td>
                      <td className="py-3.5 px-4 font-mono font-bold text-emerald-400">{val} % VWC</td>
                      <td className="py-3.5 px-4 text-slate-400">50% – 75%</td>
                      <td className="py-3.5 px-4 font-mono text-xs text-slate-400">-68 dBm (LoRa)</td>
                      <td className="py-3.5 px-4">
                        <span className="px-2.5 py-0.5 rounded-full text-xs bg-emerald-500/15 text-emerald-400 border border-emerald-500/30">
                          Optimal
                        </span>
                      </td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          </section>
        )}

        {/* ACTUATOR CONTROLS TAB */}
        {activeTab === 'controls' && (
          <section className="bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-6 space-y-6">
            <div className="flex items-center justify-between">
              <div>
                <h2 className="text-lg font-bold text-white">Actuator Control Matrix</h2>
                <p className="text-xs text-slate-400 mt-0.5">
                  Manual override and duty-cycle sliders for greenhouse climate equipment
                </p>
              </div>
              <button
                onClick={() => toggleActuator('autoMode')}
                className={`px-4 py-2 rounded-xl text-xs font-semibold border transition ${
                  actuators.autoMode
                    ? 'bg-emerald-500/15 border-emerald-500/40 text-emerald-300'
                    : 'bg-slate-800 border-slate-700 text-slate-300'
                }`}
              >
                {actuators.autoMode ? 'Mode: Edge AI Autonomous' : 'Mode: Manual Override'}
              </button>
            </div>

            <div className="grid grid-cols-1 md:grid-cols-3 gap-5">
              {[
                {
                  key: 'misting',
                  title: 'High-Pressure Misting',
                  desc: 'Controls Air Humidity & VPD balance',
                  icon: CloudRain
                },
                {
                  key: 'fan',
                  title: 'Convection & Exhaust Fans',
                  desc: 'Reduces excess Air Temperature',
                  icon: Fan
                },
                {
                  key: 'dripPump',
                  title: 'Zone Drip Irrigation Pump',
                  desc: 'Maintains target Soil Moisture',
                  icon: Droplets
                }
              ].map((dev) => {
                const Icon = dev.icon;
                const active = actuators[dev.key];
                return (
                  <div
                    key={dev.key}
                    className="bg-slate-950/70 border border-slate-800 rounded-2xl p-5 flex flex-col justify-between gap-4"
                  >
                    <div className="flex items-start justify-between">
                      <div className="w-11 h-11 rounded-xl bg-slate-900 border border-slate-800 flex items-center justify-center text-emerald-400">
                        <Icon className="w-5 h-5" />
                      </div>
                      <button
                        onClick={() => toggleActuator(dev.key)}
                        className={`px-3.5 py-1.5 rounded-xl text-xs font-bold transition ${
                          active
                            ? 'bg-emerald-500 text-slate-950'
                            : 'bg-slate-800 text-slate-300 hover:bg-slate-700'
                        }`}
                      >
                        {active ? 'ACTIVE' : 'TURN ON'}
                      </button>
                    </div>
                    <div>
                      <h3 className="font-semibold text-white">{dev.title}</h3>
                      <p className="text-xs text-slate-400 mt-1">{dev.desc}</p>
                    </div>
                  </div>
                );
              })}
            </div>
          </section>
        )}

        {/* EDGE AUTOMATION TAB */}
        {activeTab === 'automation' && (
          <section className="bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-6 space-y-4">
            <div>
              <h2 className="text-lg font-bold text-white">Edge Automation Rules (ESP32 Central)</h2>
              <p className="text-xs text-slate-400 mt-0.5">
                Closed-loop triggers bound to Air Temperature, Air Humidity, and Soil Moisture thresholds
              </p>
            </div>

            <div className="space-y-3">
              {rules.map((rule) => (
                <div
                  key={rule.id}
                  className="bg-slate-950/70 border border-slate-800 rounded-xl p-4 flex flex-col sm:flex-row sm:items-center justify-between gap-4"
                >
                  <div>
                    <div className="flex items-center gap-2.5">
                      <span className="font-semibold text-white text-sm">{rule.name}</span>
                      <span className="text-[11px] font-mono px-2 py-0.5 rounded bg-slate-800 text-amber-300">
                        IF {rule.condition}
                      </span>
                    </div>
                    <p className="text-xs text-slate-400 mt-1">THEN {rule.action}</p>
                  </div>
                  <button
                    onClick={() =>
                      setRules((prev) =>
                        prev.map((r) => (r.id === rule.id ? { ...r, enabled: !r.enabled } : r))
                      )
                    }
                    className={`px-3.5 py-1.5 rounded-xl text-xs font-semibold border transition self-start sm:self-center ${
                      rule.enabled
                        ? 'bg-emerald-500/15 border-emerald-500/40 text-emerald-300'
                        : 'bg-slate-800 border-slate-700 text-slate-400'
                    }`}
                  >
                    {rule.enabled ? 'Enabled' : 'Disabled'}
                  </button>
                </div>
              ))}
            </div>
          </section>
        )}

        {/* OTA FIRMWARE MANAGEMENT TAB (Synced with ota_fastAPI_2.py) */}
        {activeTab === 'ota' && (
          <section className="space-y-6">
            {/* Server Endpoint Config Banner */}
            <div className="bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-5 flex flex-col md:flex-row md:items-center justify-between gap-4">
              <div className="flex items-center gap-3">
                <div className="w-10 h-10 rounded-xl bg-sky-500/15 border border-sky-500/30 flex items-center justify-center text-sky-400">
                  <Server className="w-5 h-5" />
                </div>
                <div>
                  <h2 className="text-base font-bold text-white">ESP32 Central — FastAPI OTA Gateway</h2>
                  <p className="text-xs text-slate-400">
                    Connected to <code className="text-sky-300">ota_fastAPI_2.py</code> (HTTP Binary Server + Mosquitto MQTT)
                  </p>
                </div>
              </div>

              <div className="flex flex-wrap items-center gap-2.5">
                <input
                  type="text"
                  value={otaServerUrl}
                  onChange={(e) => setOtaServerUrl(e.target.value)}
                  placeholder="http://127.0.0.1:8080"
                  className="bg-slate-950 border border-slate-700 rounded-xl px-3.5 py-2 text-xs font-mono text-slate-200 w-56 focus:outline-none focus:border-emerald-500"
                />
                <button
                  onClick={fetchOtaData}
                  className="px-3 py-2 rounded-xl bg-slate-800 hover:bg-slate-700 border border-slate-700 text-xs font-medium text-slate-200 flex items-center gap-1.5 transition"
                >
                  <RefreshCw className="w-3.5 h-3.5" />
                  Sync
                </button>
                <button
                  onClick={runOtaSimulation}
                  className="px-3 py-2 rounded-xl bg-amber-500/15 hover:bg-amber-500/25 border border-amber-500/30 text-amber-300 text-xs font-semibold flex items-center gap-1.5 transition"
                >
                  <Play className="w-3.5 h-3.5" />
                  Simulate OTA
                </button>
              </div>
            </div>

            {/* 2-Column OTA Control & Live Status */}
            <div className="grid grid-cols-1 lg:grid-cols-2 gap-6">
              {/* Left Column: Active Package & Upload Form */}
              <div className="bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-6 space-y-5">
                <div className="flex items-center justify-between">
                  <h3 className="text-sm font-semibold uppercase tracking-wider text-slate-400 flex items-center gap-2">
                    <FileCode className="w-4 h-4 text-emerald-400" />
                    Active Firmware Package
                  </h3>
                  <span
                    className={`text-[11px] font-mono px-2.5 py-0.5 rounded border ${
                      firmwareInfo.exists
                        ? 'bg-emerald-500/15 text-emerald-400 border-emerald-500/30'
                        : 'bg-rose-500/15 text-rose-400 border-rose-500/30'
                    }`}
                  >
                    {firmwareInfo.exists ? 'READY' : 'MISSING'}
                  </span>
                </div>

                {/* Metadata Box */}
                <div className="bg-slate-950/75 border border-slate-800/90 rounded-xl p-4 space-y-3 text-xs">
                  <div className="flex justify-between items-center">
                    <span className="text-slate-400">Target Version</span>
                    <span className="font-mono font-bold text-sky-400 bg-sky-500/15 border border-sky-500/30 px-2.5 py-0.5 rounded">
                      v{firmwareInfo.version}
                    </span>
                  </div>
                  <div className="flex justify-between items-center">
                    <span className="text-slate-400">Binary Artifact</span>
                    <span className="font-mono text-slate-200">firmware.bin</span>
                  </div>
                  <div className="flex justify-between items-center">
                    <span className="text-slate-400">Payload Size</span>
                    <span className="font-mono text-slate-200">
                      {firmwareInfo.exists ? `${firmwareInfo.size.toLocaleString()} bytes` : 'No firmware.bin uploaded'}
                    </span>
                  </div>
                  <div className="pt-1">
                    <span className="text-slate-400 block mb-1.5">SHA-256 Checksum</span>
                    <div className="flex items-center justify-between gap-2 bg-slate-900 border border-slate-800 rounded-lg px-3 py-2">
                      <span className="font-mono text-[11px] text-slate-400 truncate">
                        {firmwareInfo.sha256}
                      </span>
                      <button
                        type="button"
                        onClick={() => {
                          if (firmwareInfo.sha256 !== 'N/A') {
                            navigator.clipboard.writeText(firmwareInfo.sha256);
                            setOtaAlert({ type: 'success', text: 'SHA-256 checksum copied to clipboard.' });
                          }
                        }}
                        className="px-2 py-1 rounded bg-slate-800 hover:bg-slate-700 text-[11px] text-slate-200 flex items-center gap-1 shrink-0"
                      >
                        <Copy className="w-3 h-3" /> Copy
                      </button>
                    </div>
                  </div>
                </div>

                {/* Upload Form */}
                <form onSubmit={handleFirmwareUpload} className="space-y-4">
                  <div>
                    <label className="text-xs font-medium text-slate-300 block mb-1.5">
                      1. New Release Version (must differ from v{firmwareInfo.version})
                    </label>
                    <input
                      type="text"
                      value={newVersion}
                      onChange={(e) => setNewVersion(e.target.value)}
                      placeholder="e.g. 1.0.2"
                      className="w-full bg-slate-950 border border-slate-800 rounded-xl px-3.5 py-2.5 text-sm font-mono text-white focus:outline-none focus:border-emerald-500"
                    />
                  </div>

                  <div>
                    <label className="text-xs font-medium text-slate-300 block mb-1.5">
                      2. Compiled Firmware Binary (.bin)
                    </label>
                    <div
                      onClick={() => fileInputRef.current?.click()}
                      className="border-2 border-dashed border-slate-700 hover:border-emerald-500/60 bg-slate-950/50 hover:bg-emerald-500/5 rounded-xl p-5 text-center cursor-pointer transition"
                    >
                      <input
                        ref={fileInputRef}
                        type="file"
                        accept=".bin"
                        onChange={(e) => setSelectedFile(e.target.files?.[0] || null)}
                        className="hidden"
                      />
                      <UploadCloud className="w-7 h-7 text-emerald-400 mx-auto mb-2" />
                      <div className="text-sm font-semibold text-white">
                        {selectedFile
                          ? `${selectedFile.name} (${(selectedFile.size / 1024).toFixed(1)} KB)`
                          : 'Click to browse or select .bin file'}
                      </div>
                      <div className="text-xs text-slate-500 mt-1">
                        Only compiled ESP32 binary images (*.bin) are accepted
                      </div>
                    </div>
                  </div>

                  <button
                    type="submit"
                    disabled={uploading}
                    className="w-full py-2.5 px-4 rounded-xl bg-emerald-500 hover:bg-emerald-400 disabled:opacity-50 text-slate-950 font-semibold text-sm flex items-center justify-center gap-2 transition"
                  >
                    <UploadCloud className="w-4 h-4" />
                    {uploading ? 'Uploading Binary...' : 'Upload Binary to Server'}
                  </button>
                </form>

                <div className="border-t border-slate-800 pt-4">
                  <button
                    type="button"
                    onClick={() => setShowOtaConfirm(true)}
                    className="w-full py-2.5 px-4 rounded-xl bg-gradient-to-r from-blue-600 to-sky-500 hover:from-blue-500 hover:to-sky-400 text-white font-semibold text-sm flex items-center justify-center gap-2 shadow-lg shadow-blue-500/20 transition"
                  >
                    <Play className="w-4 h-4" />
                    Trigger OTA_UPDATE via MQTT
                  </button>
                </div>

                {otaAlert && (
                  <div
                    className={`p-3 rounded-xl text-xs font-medium border flex items-center gap-2 ${
                      otaAlert.type === 'success'
                        ? 'bg-emerald-500/15 border-emerald-500/30 text-emerald-300'
                        : otaAlert.type === 'error'
                        ? 'bg-rose-500/15 border-rose-500/30 text-rose-300'
                        : 'bg-sky-500/15 border-sky-500/30 text-sky-300'
                    }`}
                  >
                    <AlertTriangle className="w-4 h-4 shrink-0" />
                    <span>{otaAlert.text}</span>
                  </div>
                )}
              </div>

              {/* Right Column: ESP32 Central Live Status Logs */}
              <div className="bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-6 flex flex-col justify-between">
                <div>
                  <div className="flex items-center justify-between mb-4">
                    <h3 className="text-sm font-semibold uppercase tracking-wider text-slate-400 flex items-center gap-2">
                      <ShieldCheck className="w-4 h-4 text-sky-400" />
                      ESP32 Central Live Status
                    </h3>
                    <span className="text-[11px] font-mono text-slate-500">POLLING: 2.0s</span>
                  </div>

                  <div className="bg-slate-950/80 border border-slate-800/90 rounded-xl p-3.5 h-[430px] overflow-y-auto space-y-2.5">
                    {otaLogs.map((item, idx) => (
                      <div
                        key={idx}
                        className="bg-slate-900/80 border border-slate-800/80 rounded-xl p-3 space-y-1.5"
                      >
                        <div className="flex items-center justify-between">
                          <div className="flex items-center gap-2">
                            <span
                              className={`text-[10px] font-mono font-bold px-2 py-0.5 rounded border uppercase ${getBadgeStyle(
                                item.state
                              )}`}
                            >
                              {item.state}
                            </span>
                            <span className="text-[11px] font-mono text-slate-400 bg-slate-800 px-1.5 py-0.5 rounded">
                              v{item.version}
                            </span>
                          </div>
                          <span className="text-[11px] font-mono text-slate-500">{item.time}</span>
                        </div>
                        <p className="text-xs text-slate-200 leading-relaxed">{item.detail}</p>
                      </div>
                    ))}
                  </div>
                </div>

                <div className="mt-4 pt-3 border-t border-slate-800 flex flex-wrap justify-between text-[11px] font-mono text-slate-500">
                  <span>CMD: esp/central/cmd</span>
                  <span>SUB: esp/central/ota_status</span>
                </div>
              </div>
            </div>
          </section>
        )}

        {/* MQTT STREAM TAB */}
        {activeTab === 'logs' && (
          <section className="bg-slate-900/70 backdrop-blur-md border border-slate-800/80 rounded-2xl p-6 space-y-4">
            <div className="flex items-center justify-between">
              <div>
                <h2 className="text-lg font-bold text-white">Full MQTT Packet Inspector</h2>
                <p className="text-xs text-slate-400 mt-0.5">
                  Real-time telemetry, actuator RPCs, and OTA status messages
                </p>
              </div>
              <button
                onClick={() => setMqttLogs([])}
                className="px-3 py-1.5 rounded-xl bg-slate-800 hover:bg-slate-700 text-xs text-slate-300 transition"
              >
                Clear Console
              </button>
            </div>

            <div className="bg-slate-950 border border-slate-800 rounded-xl p-4 h-[460px] overflow-y-auto space-y-2.5 font-mono text-xs">
              {mqttLogs.length === 0 ? (
                <div className="text-slate-500 text-center py-12">Waiting for incoming MQTT frames...</div>
              ) : (
                mqttLogs.map((log) => (
                  <div key={log.id} className="bg-slate-900/70 border border-slate-800/80 rounded-lg p-3">
                    <div className="flex justify-between text-[11px] mb-1">
                      <span className="text-emerald-400 font-semibold">{log.topic}</span>
                      <span className="text-slate-500">{log.time}</span>
                    </div>
                    <div className="text-slate-200 break-all">{log.payload}</div>
                  </div>
                ))
              )}
            </div>
          </section>
        )}
      </main>

      {/* Confirmation Modal for Dispatching OTA_UPDATE */}
      {showOtaConfirm && (
        <div className="fixed inset-0 z-50 bg-black/70 backdrop-blur-sm flex items-center justify-center p-4">
          <div className="bg-slate-900 border border-slate-700 rounded-2xl max-w-md w-full p-6 space-y-4 shadow-2xl">
            <div className="flex items-center justify-between">
              <h3 className="text-base font-bold text-white flex items-center gap-2">
                <AlertTriangle className="w-5 h-5 text-amber-400" />
                Confirm OTA Deployment
              </h3>
              <button
                onClick={() => setShowOtaConfirm(false)}
                className="text-slate-400 hover:text-white"
              >
                <X className="w-5 h-5" />
              </button>
            </div>
            <p className="text-xs text-slate-300 leading-relaxed">
              This will publish <code className="text-sky-400 font-mono">OTA_UPDATE</code> to topic{' '}
              <code className="text-emerald-400 font-mono">esp/central/cmd</code>. ESP32 Central will download{' '}
              <strong className="text-white">firmware.bin (v{firmwareInfo.version})</strong> and reboot upon verification.
            </p>
            <div className="flex justify-end gap-3 pt-2">
              <button
                onClick={() => setShowOtaConfirm(false)}
                className="px-4 py-2 rounded-xl bg-slate-800 hover:bg-slate-700 text-xs font-semibold text-slate-300"
              >
                Cancel
              </button>
              <button
                onClick={handleTriggerOta}
                className="px-4 py-2 rounded-xl bg-blue-600 hover:bg-blue-500 text-xs font-semibold text-white"
              >
                Dispatch OTA_UPDATE
              </button>
            </div>
          </div>
        </div>
      )}
    </div>
  );
}
