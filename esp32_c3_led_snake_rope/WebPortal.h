#pragma once
#include <Arduino.h>

// ============================================================================
// EMBEDDED WEB CONFIGURATION PORTAL (PROGMEM)
// Fully Editable Button Colors (Presets + Custom RGB Picker) & ESP32-C3 GPIOs
// Whatever button colors the user chooses are the EXACT colors that run in the
// WS2812B LED Snake Rope to match their physical hardware buttons!
// ============================================================================

const char PORTAL_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1">
<title>LED Snake Rope — Hardware Config</title>
<style>
:root{
  --bg:#11141c;--card:#1b202e;--line:#2d354b;--txt:#eef2ff;--mut:#94a3b8;
  --pri:#1fa3ec;--ok:#16c667;--err:#ef4444;--warn:#f59e0b;
}
*{box-sizing:border-box;margin:0;padding:0;font-family:'Segoe UI',system-ui,sans-serif}
body{background:var(--bg);color:var(--txt);padding:12px;max-width:540px;margin:0 auto 40px}
.hdr{text-align:center;padding:10px 0 14px;border-bottom:1px solid var(--line);margin-bottom:12px}
.hdr h1{font-size:20px;letter-spacing:1px}
.hdr small{color:var(--mut);font-size:12px}
.tabs{display:grid;grid-template-columns:repeat(4,1fr);gap:6px;margin-bottom:12px}
.tab{background:var(--card);border:1px solid var(--line);color:var(--mut);padding:9px 4px;border-radius:9px;font-size:12px;font-weight:700;cursor:pointer;text-align:center}
.tab.act{background:var(--pri);color:#fff;border-color:var(--pri)}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:14px;margin-bottom:12px}
.card h2{font-size:14px;text-transform:uppercase;letter-spacing:1px;color:var(--pri);margin-bottom:10px;display:flex;justify-content:space-between;align-items:center}
.row{display:flex;justify-content:space-between;align-items:center;padding:6px 0;border-bottom:1px solid rgba(255,255,255,.05);font-size:13px}
.row:last-child{border-bottom:none}
label{display:block;font-size:12px;color:var(--mut);margin:9px 0 4px;font-weight:600}
select,input[type=number],input[type=text],input[type=password]{
  width:100%;background:#0f131d;border:1px solid var(--line);color:#fff;padding:9px 10px;border-radius:8px;font-size:13px
}
input[type=range]{width:100%;accent-color:var(--pri)}
.btn-slot{background:#121724;border:1.5px solid var(--line);border-radius:11px;padding:10px;margin-bottom:9px}
.slot-top{display:flex;justify-content:space-between;align-items:center;margin-bottom:7px}
.slot-badge{display:inline-flex;align-items:center;gap:6px;font-size:12.5px;font-weight:800;padding:3px 10px;border-radius:99px;background:#1e263b}
.slot-dot{width:12px;height:12px;border-radius:50%;display:inline-block;border:1px solid rgba(255,255,255,.5)}
.slot-grid{display:grid;grid-template-columns:1.25fr 40px 1fr;gap:6px;align-items:center}
.slot-name-row{display:grid;grid-template-columns:1fr auto;gap:6px;margin-top:6px;align-items:center}
.c-pick{width:40px;height:36px;border:1px solid var(--line);border-radius:8px;background:#0f131d;cursor:pointer;padding:2px}
.btn{width:100%;padding:11px;border:none;border-radius:9px;font-weight:700;font-size:13.5px;cursor:pointer;margin-top:8px;color:#fff;background:var(--pri);transition:opacity .15s}
.btn:active{opacity:.8}
.btn.ok{background:var(--ok)}
.btn.err{background:var(--err)}
.btn.sec{background:#2a3246}
.btn.sm{width:auto;padding:7px 11px;margin:0;font-size:11.5px}
.grid2{display:grid;grid-template-columns:1fr 1fr;gap:8px}
.strip-box{background:#0a0d14;border:1px solid var(--line);border-radius:10px;padding:10px;margin:8px 0;overflow-x:auto}
.leds{display:flex;gap:3px;align-items:center;min-height:20px}
.led{flex:1;min-width:6px;height:14px;border-radius:4px;background:#1c2233;transition:background .08s}
.b-pills{display:flex;gap:6px;flex-wrap:wrap;margin-top:8px}
.b-pill{flex:1;min-width:75px;padding:8px 6px;border-radius:8px;text-align:center;font-size:11.5px;font-weight:800;border:2px solid rgba(255,255,255,.22);cursor:pointer;user-select:none}
.b-pill.down{transform:scale(.95);outline:2px solid #fff}
.msg{padding:9px 12px;border-radius:8px;font-size:12.5px;font-weight:700;margin-bottom:10px;display:none}
.msg.ok{display:block;background:rgba(22,198,103,.18);border:1px solid var(--ok);color:#75ffae}
.msg.err{display:block;background:rgba(239,68,68,.18);border:1px solid var(--err);color:#fca5a5}
.hidden{display:none!important}
.pwr-note{font-size:11px;color:var(--warn);margin-top:4px}
.hint-box{background:rgba(31,163,236,.1);border:1px solid rgba(31,163,236,.35);border-radius:9px;padding:8px 10px;font-size:11.5px;color:#cbeafe;margin-bottom:10px;line-height:1.4}
</style>
</head>
<body>

<div class="hdr">
  <h1>🐍 LED Snake Rope</h1>
  <small id="devSub">ESP32-C3 Real-Time Controller • Live Web Setup</small>
</div>

<div id="toast" class="msg"></div>

<div class="tabs">
  <div class="tab" id="tbtn-live" onclick="showTab('live')">Live</div>
  <div class="tab" id="tbtn-gpio" onclick="showTab('gpio')">Buttons/LED</div>
  <div class="tab" id="tbtn-game" onclick="showTab('game')">Game</div>
  <div class="tab" id="tbtn-wifi" onclick="showTab('wifi')">WiFi/OTA</div>
</div>

<!-- ================= TAB 1: LIVE STATUS & GPIO TESTER ================= -->
<div id="tab-live">
  <div class="card">
    <h2>Live LED Rope <span id="stState" style="color:#75ffae;font-size:12px">IDLE</span></h2>
    <div class="strip-box">
      <div id="ledPreview" class="leds"></div>
    </div>
    <div style="display:flex;justify-content:space-between;font-size:11px;color:var(--mut)">
      <span id="lblEnd0">🏠 Igloo / Buttons</span>
      <span id="lblEndN">🐍 Snake Spawn</span>
    </div>

    <div style="margin-top:10px">
      <div style="display:flex;justify-content:space-between;align-items:center">
        <small style="color:var(--mut);font-size:11px">Your Configured Buttons (Tap to Test):</small>
        <button class="btn sec sm" type="button" onclick="showTab('gpio')">✏️ Edit Button Colors / Pins</button>
      </div>
      <div id="liveBtns" class="b-pills"></div>
    </div>

    <div class="grid2" style="margin-top:10px">
      <button class="btn ok" onclick="apiCmd('start')">▶ Start Game</button>
      <button class="btn sec" onclick="apiCmd('test')">🌈 Test Strip</button>
    </div>
  </div>

  <div class="card">
    <h2>Telemetry</h2>
    <div class="row"><span>Wave / Mode</span><strong id="stWave">1</strong></div>
    <div class="row"><span>Score / Best</span><strong id="stScore">0 / 0</strong></div>
    <div class="row"><span>Snake Remaining</span><strong id="stLeft">0 LEDs</strong></div>
    <div class="row"><span>Active Buttons &amp; Strip</span><strong id="stHw">3 Buttons • 60 LEDs</strong></div>
    <div class="row"><span>WiFi / IP</span><strong id="stIp">192.168.4.1</strong></div>
  </div>
</div>

<!-- ================= TAB 2: BUTTON COLOR & GPIO CONFIG ================= -->
<div id="tab-gpio" class="hidden">
  <div class="card">
    <h2>Hardware Buttons &amp; Color Matching</h2>
    <div class="hint-box">
      💡 Select how many physical buttons you have (<strong>3, 4, or 5</strong>), then choose the <strong>exact color</strong> and <strong>GPIO pin</strong> of each physical button. Only your chosen button colors will appear in the LED Snake Rope!
    </div>

    <label>Number of Buttons</label>
    <select id="numColors" onchange="syncDraftFromDOM();renderColorRows()">
      <option value="3">3 Buttons</option>
      <option value="4">4 Buttons</option>
      <option value="5">5 Buttons</option>
    </select>

    <label style="margin-top:12px">Configure Each Physical Button (Color + Fine Shade + GPIO)</label>
    <div id="colorRows"></div>

    <button class="btn ok" onclick="saveConfig()">💾 Save &amp; Match Rope Colors Live</button>
  </div>

  <div class="card">
    <h2>Addressable LED Strip (WS2812B)</h2>
    <div class="grid2">
      <div>
        <label>LED Data GPIO</label>
        <select id="ledPin"></select>
      </div>
      <div>
        <label>Total LEDs (10–300)</label>
        <input type="number" id="ledCount" min="10" max="300" value="60" oninput="calcPower()">
      </div>
    </div>

    <div class="grid2">
      <div>
        <label>LED Color Order</label>
        <select id="colorOrder">
          <option value="0">GRB (WS2812B / SK6812)</option>
          <option value="1">RGB (WS2811)</option>
          <option value="2">BRG</option>
        </select>
      </div>
      <div>
        <label>Console / Home End</label>
        <select id="reverseStrip">
          <option value="0">LED 0 near Buttons</option>
          <option value="1">Last LED near Buttons</option>
        </select>
      </div>
    </div>

    <label>Brightness: <strong id="briLbl">150</strong> / 255</label>
    <input type="range" id="brightness" min="15" max="255" value="150" oninput="document.getElementById('briLbl').textContent=this.value;calcPower()">
    <div id="pwrEst" class="pwr-note">Est. active game current: ~0.45 A @ 5V</div>

    <label>Piezo Buzzer GPIO (Optional Sound FX)</label>
    <select id="buzzerPin"></select>

    <button class="btn ok" onclick="saveConfig()">💾 Save &amp; Apply All Hardware Settings</button>
  </div>
</div>

<!-- ================= TAB 3: GAMEPLAY SETTINGS ================= -->
<div id="tab-game" class="hidden">
  <div class="card">
    <h2>Gameplay &amp; Difficulty</h2>
    <label>Preset Mode</label>
    <select id="preset" onchange="applyPreset(this.value)">
      <option value="custom">-- Custom Settings --</option>
      <option value="kid">👶 Toddler / Kid Mode (Slow, No Miss Penalty)</option>
      <option value="normal">🕹️ Normal Arcade (Waves + Power-Ups)</option>
      <option value="fast">⚡ Pro Reflex Rush (Fast + Strict)</option>
    </select>

    <div class="grid2">
      <div>
        <label>Game Mode</label>
        <select id="endlessMode">
          <option value="0">Wave Campaign</option>
          <option value="1">Endless Stream</option>
        </select>
      </div>
      <div>
        <label>Start Snake Length</label>
        <input type="number" id="startLen" min="4" max="60" value="12">
      </div>
    </div>

    <div class="grid2">
      <div>
        <label>Move Speed (ms / LED)</label>
        <input type="number" id="stepMs" min="50" max="5000" value="240">
      </div>
      <div>
        <label>Wrong Button Penalty</label>
        <select id="missPenalty">
          <option value="0">None (Kid Friendly)</option>
          <option value="1">Shot Sticks (+1 Extra Pixel — Original)</option>
          <option value="2">Hard (+1 Pixel &amp; Snake Surges)</option>
        </select>
      </div>
    </div>

    <label>Rainbow / Bomb Power-Up LEDs</label>
    <select id="powerUps">
      <option value="1">Enabled (Rainbow Wildcard &amp; Bomb Blast)</option>
      <option value="0">Disabled (Pure Classic 1-by-1 Color Match)</option>
    </select>

    <button class="btn ok" onclick="saveConfig()">💾 Save Gameplay Settings</button>
  </div>
</div>

<!-- ================= TAB 4: SMARTIOT-WIFIMANAGER & OTA ================= -->
<div id="tab-wifi" class="hidden">
  <div class="card">
    <h2>SmartIoT-WiFiManager Status</h2>
    <div class="hint-box">
      📡 WiFi is managed by <strong>SmartIoT-WiFiManager</strong> (Dual WiFi1/WiFi2 failover, Static IP, LittleFS persistence &amp; mDNS). Hold <strong>Button 1 for 5s</strong> anytime or tap below to launch the WiFi Setup Captive Portal.
    </div>
    <div class="row"><span>WiFi State</span><strong id="wState">--</strong></div>
    <div class="row"><span>Connected SSID</span><strong id="wSsid">--</strong></div>
    <div class="row"><span>IP / mDNS</span><strong id="wIp">--</strong></div>
    <div class="row"><span>Signal (RSSI)</span><strong id="wRssi">--</strong></div>
    <div class="row"><span>WiFi Uptime / Reconnects</span><strong id="wUp">--</strong></div>
    <div class="row"><span>MAC Address</span><strong id="wMac">--</strong></div>
    <button class="btn" onclick="openWifiPortal()">📡 Open SmartIoT WiFi Setup Portal</button>
  </div>

  <div class="card">
    <h2>System Tools &amp; OTA</h2>
    <div class="grid2">
      <button class="btn sec" onclick="exportCfg()">⬇ Backup JSON</button>
      <button class="btn sec" id="btnReboot" onclick="apiCmd('reboot')">🔄 Restart Device</button>
    </div>
    <div class="grid2">
      <button class="btn sec" onclick="if(confirm('Reset GPIO & Game settings to defaults? (WiFi stays connected)'))apiCmd('factory')">↩ Reset Game/GPIO</button>
      <button class="btn err" onclick="if(confirm('FULL Factory Reset? Erases GPIO, Game & WiFi credentials and opens Setup Portal!'))fullFactoryReset()">⚠️ Full Factory Reset</button>
    </div>

    <form method="POST" action="/api/ota" enctype="multipart/form-data" style="margin-top:12px;border-top:1px solid var(--line);padding-top:10px">
      <label>OTA Firmware Upgrade (.bin)</label>
      <input type="file" name="update" accept=".bin" style="font-size:12px;margin-bottom:6px;color:var(--mut)">
      <button type="submit" class="btn sec">⬆ Upload Firmware (.bin)</button>
    </form>
  </div>
</div>

<script>
// Valid ESP32-C3 GPIOs (GPIOs 11-17 excluded — reserved for internal SPI Flash!)
const C3_PINS = [
  {v:0,  t:"GPIO 0"},
  {v:1,  t:"GPIO 1"},
  {v:2,  t:"GPIO 2 (Strap)"},
  {v:3,  t:"GPIO 3"},
  {v:4,  t:"GPIO 4"},
  {v:5,  t:"GPIO 5"},
  {v:6,  t:"GPIO 6"},
  {v:7,  t:"GPIO 7"},
  {v:8,  t:"GPIO 8 (LED)"},
  {v:9,  t:"GPIO 9 (BOOT)"},
  {v:10, t:"GPIO 10"},
  {v:18, t:"GPIO 18 (USB-)"},
  {v:19, t:"GPIO 19 (USB+)"},
  {v:20, t:"GPIO 20 (RX)"},
  {v:21, t:"GPIO 21 (TX)"}
];

// Valid ESP8266 Wemos D1 Mini GPIOs (D8/GPIO15 has external pull-down -> output only)
const D1_PINS = [
  {v:5,  t:"D1 (GPIO 5)"},
  {v:4,  t:"D2 (GPIO 4)"},
  {v:14, t:"D5 (GPIO 14)"},
  {v:12, t:"D6 (GPIO 12)"},
  {v:13, t:"D7 (GPIO 13)"},
  {v:2,  t:"D4 (GPIO 2 / LED)"},
  {v:0,  t:"D3 (GPIO 0 / FLASH)"},
  {v:15, t:"D8 (GPIO 15 / OUT Only)", outOnly:true}
];

function getBoardPins(){
  return cfg.board === 'esp8266' ? D1_PINS : C3_PINS;
}

function pinShortLabel(v){
  const found = getBoardPins().find(p => p.v === Number(v));
  return found ? found.t.split(' /')[0] : ('GPIO ' + v);
}

// All common physical arcade push-button colors sold in hardware stores + Custom RGB
const COLOR_PRESETS = [
  {name:"Blue",   hex:"#0066ff", label:"🔵 Blue"},
  {name:"Green",  hex:"#00e64d", label:"🟢 Green"},
  {name:"Red",    hex:"#ff1a3c", label:"🔴 Red"},
  {name:"Yellow", hex:"#ffcc00", label:"🟡 Yellow"},
  {name:"White",  hex:"#ffffff", label:"⚪ White"},
  {name:"Orange", hex:"#ff6600", label:"🟠 Orange"},
  {name:"Purple", hex:"#b800ff", label:"🟣 Purple"},
  {name:"Cyan",   hex:"#00e5ff", label:"🩵 Cyan"},
  {name:"Pink",   hex:"#ff2aa5", label:"🩷 Pink"}
];

let cfg = {
  board: "esp32c3",
  numColors: 3,
  btnActiveLow: 1,
  ledPin: 4,
  ledCount: 60,
  colorOrder: 0,
  reverseStrip: 0,
  brightness: 150,
  buzzerPin: 5,
  endlessMode: 0,
  startLen: 12,
  stepMs: 240,
  missPenalty: 1,
  powerUps: 1,
  colors: [
    {name:"Blue",   hex:"#0066ff", pin:0},
    {name:"Green",  hex:"#00e64d", pin:1},
    {name:"Red",    hex:"#ff1a3c", pin:3},
    {name:"Yellow", hex:"#ffcc00", pin:6},
    {name:"White",  hex:"#ffffff", pin:7}
  ]
};

function showTab(id){
  ['live','gpio','game','wifi'].forEach(t=>{
    document.getElementById('tab-'+t).classList.toggle('hidden', t!==id);
    document.getElementById('tbtn-'+t).classList.toggle('act', t===id);
  });
}

function toast(txt, ok=true){
  const el = document.getElementById('toast');
  el.textContent = txt;
  el.className = 'msg ' + (ok ? 'ok' : 'err');
  window.scrollTo({top:0, behavior:'smooth'});
  setTimeout(()=>{ el.className='msg'; }, 3800);
}

function pinOptionsHtml(selected, allowNone=false, forButton=false){
  let h = allowNone ? `<option value="-1" ${selected==-1?'selected':''}>None (Disabled)</option>` : '';
  getBoardPins().forEach(p=>{
    if(forButton && p.outOnly) return;
    h += `<option value="${p.v}" ${Number(selected)===p.v?'selected':''}>${p.t}</option>`;
  });
  return h;
}

function presetOptionsHtml(curHex){
  const low = (curHex||'').toLowerCase();
  let matched = false;
  let h = '';
  COLOR_PRESETS.forEach(p=>{
    const sel = p.hex.toLowerCase() === low;
    if(sel) matched = true;
    h += `<option value="${p.hex}" data-name="${p.name}" ${sel?'selected':''}>${p.label}</option>`;
  });
  h += `<option value="custom" ${!matched?'selected':''}>🎨 Custom RGB...</option>`;
  return h;
}

function syncDraftFromDOM(){
  for(let i=0;i<5;i++){
    const hx = document.getElementById('chex_'+i);
    const nm = document.getElementById('cname_'+i);
    const pn = document.getElementById('cpin_'+i);
    if(hx && nm && pn){
      cfg.colors[i] = {name: nm.value.trim()||('Btn'+(i+1)), hex: hx.value, pin: Number(pn.value)};
    }
  }
}

function onPresetChange(idx, selEl){
  const val = selEl.value;
  if(val !== 'custom'){
    const opt = selEl.options[selEl.selectedIndex];
    const pName = opt.getAttribute('data-name') || 'Color';
    document.getElementById('chex_'+idx).value = val;
    document.getElementById('cname_'+idx).value = pName;
    updateSlotPreview(idx);
    testColor(idx); // Live-preview chosen color on the physical LED rope!
  }
}

function onColorPickerInput(idx){
  const cur = document.getElementById('chex_'+idx).value.toLowerCase();
  const sel = document.getElementById('cpre_'+idx);
  let found = 'custom';
  COLOR_PRESETS.forEach(p=>{ if(p.hex.toLowerCase()===cur) found=p.hex; });
  sel.value = found;
  updateSlotPreview(idx);
}

function updateSlotPreview(idx){
  const hx = document.getElementById('chex_'+idx).value;
  const nm = document.getElementById('cname_'+idx).value || ('Button '+(idx+1));
  const dot = document.getElementById('sdot_'+idx);
  const lbl = document.getElementById('slbl_'+idx);
  const card = document.getElementById('scard_'+idx);
  if(dot) { dot.style.background = hx; dot.style.boxShadow = '0 0 8px '+hx; }
  if(lbl) lbl.textContent = `Button ${idx+1} — ${nm}`;
  if(card) card.style.borderColor = hx;
}

function renderColorRows(){
  const n = Number(document.getElementById('numColors').value);
  const box = document.getElementById('colorRows');
  box.innerHTML = '';
  for(let i=0;i<n;i++){
    const c = cfg.colors[i];
    const row = document.createElement('div');
    row.className = 'btn-slot';
    row.id = 'scard_'+i;
    row.style.borderColor = c.hex;
    row.innerHTML = `
      <div class="slot-top">
        <span class="slot-badge">
          <i class="slot-dot" id="sdot_${i}" style="background:${c.hex};box-shadow:0 0 8px ${c.hex}"></i>
          <span id="slbl_${i}">Button ${i+1} — ${c.name}</span>
        </span>
        <button class="btn sec sm" type="button" title="Light up physical LED rope with this color to check match" onclick="testColor(${i})">⚡ Test on Rope</button>
      </div>
      <div class="slot-grid">
        <select id="cpre_${i}" onchange="onPresetChange(${i},this)" title="Select your physical button color">
          ${presetOptionsHtml(c.hex)}
        </select>
        <input type="color" class="c-pick" id="chex_${i}" value="${c.hex}" oninput="onColorPickerInput(${i})" title="Fine-tune exact LED RGB shade">
        <select id="cpin_${i}" title="GPIO pin connected to this button">${pinOptionsHtml(c.pin,false,true)}</select>
      </div>
      <div class="slot-name-row">
        <input type="text" id="cname_${i}" value="${c.name}" maxlength="11" oninput="updateSlotPreview(${i})" placeholder="Custom label (e.g. Yellow / White)">
        <small style="color:var(--mut);font-size:11px">Button Label</small>
      </div>
    `;
    box.appendChild(row);
  }
}

function calcPower(){
  const cnt = Number(document.getElementById('ledCount').value)||60;
  const bri = Number(document.getElementById('brightness').value)||150;
  const estA = ((cnt * 0.4 * 35 * (bri/255)) / 1000).toFixed(2);
  const peakA = ((cnt * 55 * (bri/255)) / 1000).toFixed(2);
  document.getElementById('pwrEst').textContent = `Est. game current: ~${estA} A (Full-white peak: ${peakA} A @ 5V)`;
}

function applyPreset(p){
  if(p==='kid'){
    document.getElementById('startLen').value = 8;
    document.getElementById('stepMs').value = 380;
    document.getElementById('missPenalty').value = 0;
    document.getElementById('powerUps').value = 0;
  } else if(p==='normal'){
    document.getElementById('startLen').value = 12;
    document.getElementById('stepMs').value = 240;
    document.getElementById('missPenalty').value = 1;
    document.getElementById('powerUps').value = 1;
  } else if(p==='fast'){
    document.getElementById('startLen').value = 18;
    document.getElementById('stepMs').value = 140;
    document.getElementById('missPenalty').value = 2;
    document.getElementById('powerUps').value = 1;
  }
}

function isLightHex(hex){
  const v = parseInt((hex||'#000000').replace('#',''), 16);
  const r = (v>>16)&255, g = (v>>8)&255, b = v&255;
  return (r*0.299 + g*0.587 + b*0.114) > 175;
}

function populateForm(){
  const is8266 = cfg.board === 'esp8266';
  document.getElementById('devSub').textContent = (is8266 ? 'ESP8266 D1 Mini' : 'ESP32-C3') + ' Real-Time Controller • Live Web Setup';
  const rb = document.getElementById('btnReboot');
  if(rb) rb.textContent = is8266 ? '🔄 Restart ESP8266' : '🔄 Restart ESP32';
  document.getElementById('numColors').value = cfg.numColors;
  document.getElementById('ledPin').innerHTML = pinOptionsHtml(cfg.ledPin, false, false);
  document.getElementById('buzzerPin').innerHTML = pinOptionsHtml(cfg.buzzerPin, true, false);
  document.getElementById('ledCount').value = cfg.ledCount;
  document.getElementById('colorOrder').value = cfg.colorOrder;
  document.getElementById('reverseStrip').value = cfg.reverseStrip ? '1' : '0';
  document.getElementById('brightness').value = cfg.brightness;
  document.getElementById('briLbl').textContent = cfg.brightness;
  document.getElementById('endlessMode').value = cfg.endlessMode ? '1' : '0';
  document.getElementById('startLen').value = cfg.startLen;
  document.getElementById('stepMs').value = cfg.stepMs;
  document.getElementById('missPenalty').value = cfg.missPenalty;
  document.getElementById('powerUps').value = cfg.powerUps ? '1' : '0';
  renderColorRows();
  calcPower();
  rebuildLiveStripDOM();
}

function rebuildLiveStripDOM(){
  const box = document.getElementById('ledPreview');
  const dispCount = Math.min(cfg.ledCount, 48);
  box.innerHTML = '';
  for(let i=0;i<dispCount;i++){
    const d = document.createElement('div');
    d.className = 'led';
    box.appendChild(d);
  }
  document.getElementById('lblEnd0').textContent = cfg.reverseStrip ? '🐍 Snake Spawn' : '🏠 Igloo / Buttons';
  document.getElementById('lblEndN').textContent = cfg.reverseStrip ? '🏠 Igloo / Buttons' : '🐍 Snake Spawn';

  const bBox = document.getElementById('liveBtns');
  bBox.innerHTML = '';
  for(let i=0;i<cfg.numColors;i++){
    const c = cfg.colors[i];
    const light = isLightHex(c.hex);
    const p = document.createElement('div');
    p.className = 'b-pill';
    p.id = 'lpill_'+i;
    p.style.background = c.hex;
    p.style.color = light ? '#0b101d' : '#ffffff';
    p.style.textShadow = light ? 'none' : '0 1px 3px rgba(0,0,0,.8)';
    p.innerHTML = `${c.name}<br><span style="font-size:10px;opacity:.85">${pinShortLabel(c.pin)}</span>`;
    p.onclick = ()=>apiCmd('press&c='+i);
    bBox.appendChild(p);
  }
}

function collectAndValidate(){
  const n = Number(document.getElementById('numColors').value);
  const used = new Map();
  const ledP = Number(document.getElementById('ledPin').value);
  const buzP = Number(document.getElementById('buzzerPin').value);
  used.set(ledP, 'LED Strip Data');
  if(buzP >= 0){
    if(used.has(buzP)) { toast(`GPIO ${buzP} conflict: Buzzer & ${used.get(buzP)}!`, false); return null; }
    used.set(buzP, 'Buzzer');
  }

  const newColors = cfg.colors.slice();
  for(let i=0;i<n;i++){
    const hexEl = document.getElementById('chex_'+i);
    const namEl = document.getElementById('cname_'+i);
    const pinEl = document.getElementById('cpin_'+i);
    if(hexEl && namEl && pinEl){
      const p = Number(pinEl.value);
      if(used.has(p)){
        toast(`GPIO ${p} conflict between Button ${i+1} (${namEl.value}) and ${used.get(p)}!`, false);
        return null;
      }
      used.set(p, `Button ${i+1}`);
      newColors[i] = {name: namEl.value.trim() || ('Btn'+(i+1)), hex: hexEl.value, pin: p};
    }
  }

  return {
    numColors: n,
    btnActiveLow: 1,
    ledPin: ledP,
    ledCount: Math.max(10, Math.min(300, Number(document.getElementById('ledCount').value)||60)),
    colorOrder: Number(document.getElementById('colorOrder').value),
    reverseStrip: Number(document.getElementById('reverseStrip').value),
    brightness: Number(document.getElementById('brightness').value),
    buzzerPin: buzP,
    endlessMode: Number(document.getElementById('endlessMode').value),
    startLen: Math.max(4, Math.min(60, Number(document.getElementById('startLen').value)||12)),
    stepMs: Math.max(50, Math.min(5000, Number(document.getElementById('stepMs').value)||240)),
    missPenalty: Number(document.getElementById('missPenalty').value),
    powerUps: Number(document.getElementById('powerUps').value),
    colors: newColors
  };
}

async function saveConfig(){
  const body = collectAndValidate();
  if(!body) return;
  try{
    const r = await fetch('/api/config', {method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(body)});
    const j = await r.json();
    if(j.ok){
      Object.assign(cfg, body);
      rebuildLiveStripDOM();
      toast('Saved! Rope colors now match your configured hardware buttons!', true);
    } else {
      toast(j.err || 'Save failed', false);
    }
  }catch(e){ toast('Connection error', false); }
}

async function openWifiPortal(){
  if(!confirm('Open SmartIoT WiFi Setup Portal? Device will restart into LEDSnake-XXXXXX hotspot so you can configure WiFi1/WiFi2 or Static IP.')) return;
  try{ await fetch('/api/cmd?a=wifiportal', {method:'POST'}); }catch(e){}
  toast('Rebooting into SmartIoT-WiFiManager Portal (LEDSnake-XXXXXX)...', true);
}

async function fullFactoryReset(){
  try{ await fetch('/api/cmd?a=factoryall', {method:'POST'}); }catch(e){}
  toast('Full Factory Reset! Rebooting into SmartIoT Setup Portal...', true);
}

async function apiCmd(c){
  try{
    const r = await fetch('/api/cmd?a='+c, {method:'POST'});
    if(!r.ok) toast('Command error: '+r.status, false);
  }catch(e){ toast('Connection error', false); }
}

function testColor(idx){
  const hex = document.getElementById('chex_'+idx).value.replace('#','');
  apiCmd('flash&hex='+hex);
}

function exportCfg(){
  const blob = new Blob([JSON.stringify(cfg, null, 2)], {type:'application/json'});
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = (cfg.board === 'esp8266' ? 'esp8266_d1mini' : 'esp32c3') + '_led_snake_config.json';
  a.click();
}

async function loadInitial(){
  showTab('live');
  try{
    const r = await fetch('/api/config');
    const j = await r.json();
    Object.assign(cfg, j);
  }catch(e){}
  populateForm();
}

async function pollStatus(){
  try{
    const r = await fetch('/api/status');
    const s = await r.json();
    document.getElementById('stState').textContent = s.state;
    document.getElementById('stWave').textContent = s.endless ? 'ENDLESS' : ('WAVE ' + s.wave);
    document.getElementById('stScore').textContent = s.score + ' / ' + s.best;
    document.getElementById('stLeft').textContent = s.left + ' LEDs';
    document.getElementById('stHw').textContent = cfg.numColors + ' Buttons • ' + cfg.ledCount + ' LEDs';
    document.getElementById('stIp').textContent = s.ip + (s.hostname ? (' • ' + s.hostname + '.local') : '');

    if(document.getElementById('wState')){
      document.getElementById('wState').textContent = s.wifiState || '--';
      document.getElementById('wSsid').textContent = s.ssid || '--';
      document.getElementById('wIp').textContent = (s.ip || '--') + (s.hostname ? (' (' + s.hostname + '.local)') : '');
      document.getElementById('wRssi').textContent = s.rssi ? (s.rssi + ' dBm') : '--';
      document.getElementById('wUp').textContent = (s.uptime || '00:00:00') + ' • ' + (s.reconnects || 0) + 'x';
      document.getElementById('wMac').textContent = s.mac || '--';
    }

    if(Array.isArray(s.btns)){
      s.btns.forEach((down, i)=>{
        const el = document.getElementById('lpill_'+i);
        if(el) el.classList.toggle('down', Boolean(down));
      });
    }
    if(Array.isArray(s.strip)){
      const leds = document.getElementById('ledPreview').children;
      for(let i=0;i<leds.length && i<s.strip.length;i++){
        leds[i].style.background = s.strip[i];
        leds[i].style.boxShadow = s.strip[i] !== '#181e2e' ? ('0 0 8px '+s.strip[i]) : 'none';
      }
    }
  }catch(e){}
}

loadInitial();
setInterval(pollStatus, 280);
</script>
</body>
</html>
)rawliteral";
