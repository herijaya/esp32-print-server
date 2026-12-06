#include "web_server.h"

#include "BTAddress.h"

#include <WiFi.h>

#include "app_config.h"
#include "config_loader.h"

namespace maxsi {

namespace {

const char kDashboardHtml[] PROGMEM = R"HTML(
<!doctype html><html lang="id"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>MAXsi Print Server</title><style>
:root{font-family:system-ui,sans-serif;color:#172033;background:#eef2f7}body{margin:0}
header{background:#172033;color:white;padding:18px 5vw}main{max-width:980px;margin:auto;padding:20px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(260px,1fr));gap:16px}
.card{background:white;border-radius:12px;padding:18px;box-shadow:0 2px 12px #17203318;margin-bottom:16px}
h1{font-size:1.35rem;margin:0}h2{font-size:1.05rem;margin:0 0 14px}.row{display:flex;justify-content:space-between;gap:12px;padding:7px 0;border-bottom:1px solid #edf0f4}.row:last-child{border:0}
label{display:block;font-size:.85rem;margin:10px 0 4px}input,select,button{box-sizing:border-box;width:100%;padding:10px;border:1px solid #cbd3df;border-radius:8px;font:inherit}button{background:#1565c0;color:white;border:0;margin-top:12px;cursor:pointer}button.secondary{background:#54657a}.check{display:flex;align-items:center;gap:8px;margin:8px 0}.check input{width:auto}.check label{margin:0}.ok{color:#168044}.bad{color:#bf3131}.muted{color:#64748b;font-size:.85rem}.device{display:grid;grid-template-columns:1fr auto;gap:8px;align-items:center;padding:9px 0;border-bottom:1px solid #edf0f4}.device button{width:auto;margin:0;padding:7px 12px}#message{position:fixed;right:18px;bottom:18px;background:#172033;color:#fff;padding:12px 16px;border-radius:8px;display:none;max-width:340px}
</style></head><body><header><h1>MAXsi Print Server</h1></header><main>
<div class="grid"><section class="card"><h2>Status</h2><div id="status">Memuat…</div></section>
<section class="card"><h2>WiFi</h2><form id="wifiForm"><label>SSID</label><input name="ssid" maxlength="32" required><label>Password</label><input id="wifiPassword" name="password" type="password" maxlength="64" placeholder="Kosong untuk jaringan tanpa password" autocomplete="new-password"><div class="check"><input id="showWifiPassword" type="checkbox"><label for="showWifiPassword">Tampilkan password</label></div><button>Simpan & hubungkan</button></form><p class="muted">Setelah tersambung, catat IP LAN di kartu Status. Setup AP tetap hidup 60 detik. Dashboard juga dapat dicoba melalui <b>http://maxsi-print.local</b>.</p></section></div>
<section class="card"><h2>Printer Bluetooth Classic</h2><div class="grid"><div><button type="button" id="scan">Scan Bluetooth</button><div id="devices"><p class="muted">Tekan Scan untuk mencari printer.</p></div></div><form id="printerForm"><label>Nama printer</label><input name="name" maxlength="64"><label>MAC address</label><input name="mac" maxlength="17" placeholder="AA:BB:CC:DD:EE:FF"><label>PIN (opsional)</label><input name="pin" type="password" maxlength="16"><button>Simpan & hubungkan</button></form></div></section>
</main><div id="message"></div><script>
const $=s=>document.querySelector(s), esc=s=>String(s??'').replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
function msg(t){const e=$('#message');e.textContent=t;e.style.display='block';setTimeout(()=>e.style.display='none',3500)}
async function api(url,opt){const r=await fetch(url,opt),j=await r.json();if(!r.ok)throw Error(j.message||'Permintaan gagal');return j}
async function status(){try{const s=await api('/api/status');const wifiState=s.wifi.connected?'Terhubung':s.wifi.connecting?'Menghubungkan…':'Terputus';const btState=s.bluetooth.connected?'Terhubung':s.bluetooth.connecting?'Menghubungkan…':'Terputus';$('#status').innerHTML=`<div class="row"><span>WiFi</span><b class="${s.wifi.connected?'ok':'bad'}">${wifiState}</b></div><div class="row"><span>IP LAN</span><b>${esc(s.wifi.ip||'-')}</b></div><div class="row"><span>Setup AP</span><b>${s.wifi.ap?esc(s.wifi.ap_ssid):'Nonaktif'}</b></div><div class="row"><span>Printer</span><b class="${s.bluetooth.connected?'ok':'bad'}">${btState}</b></div><div class="row"><span>Nama printer</span><b>${esc(s.bluetooth.name||'-')}</b></div><div class="row"><span>TCP :9100</span><b>${s.print.busy?'Sibuk':'Siap'}</b></div><div class="row"><span>Antrean job</span><b>${s.print.queue}</b></div><div class="row"><span>Jumlah job</span><b>${s.print.jobs}</b></div><div class="row"><span>Job terakhir</span><b class="${s.print.last_ok?'ok':'bad'}">${esc(s.print.last_result)}</b></div><div class="row"><span>Free heap</span><b>${s.system.free_heap} B</b></div><div class="row"><span>Minimum free heap</span><b>${s.system.min_free_heap} B</b></div><div class="row"><span>Uptime</span><b>${Math.floor(s.system.uptime/60)} menit</b></div>`;if(!$('#wifiForm [name=ssid]').value)$('#wifiForm [name=ssid]').value=s.wifi.ssid||'';if(!$('#printerForm [name=name]').value)$('#printerForm [name=name]').value=s.bluetooth.name||'';if(!$('#printerForm [name=mac]').value)$('#printerForm [name=mac]').value=s.bluetooth.mac||''}catch(e){msg(e.message)}}
function body(form){return new URLSearchParams(new FormData(form))}
$('#showWifiPassword').onchange=e=>{$('#wifiPassword').type=e.target.checked?'text':'password'};
$('#wifiForm').onsubmit=async e=>{e.preventDefault();try{const j=await api('/api/wifi',{method:'POST',body:body(e.target)});msg(j.message)}catch(x){msg(x.message)}};
$('#printerForm').onsubmit=async e=>{e.preventDefault();try{const j=await api('/api/printer',{method:'POST',body:body(e.target)});msg(j.message)}catch(x){msg(x.message)}};
$('#scan').onclick=async()=>{try{await api('/api/bluetooth/scan',{method:'POST'});$('#devices').innerHTML='<p class="muted">Scanning selama 10 detik…</p>';pollScan()}catch(e){msg(e.message)}};
async function pollScan(){try{const j=await api('/api/bluetooth/results');$('#devices').innerHTML=j.devices.map((d,i)=>`<div class="device"><span><b>${esc(d.name||'Tanpa nama')}</b><br><small>${esc(d.mac)} · RSSI ${d.rssi}</small></span><button data-i="${i}">Pilih</button></div>`).join('')||'<p class="muted">Belum ada perangkat ditemukan…</p>';$('#devices').querySelectorAll('button').forEach(b=>b.onclick=()=>{const d=j.devices[+b.dataset.i];$('#printerForm [name=name]').value=d.name;$('#printerForm [name=mac]').value=d.mac});if(j.scanning)setTimeout(pollScan,1200)}catch(e){msg(e.message)}}
status();setInterval(status,3000);
</script></body></html>)HTML";

}  // namespace

WebConfigServer::WebConfigServer(ConfigManager& config, WifiManager& wifi,
                                 BluetoothManager& bluetooth,
                                 PrintServer& print_server)
    : config_(config),
      wifi_(wifi),
      bluetooth_(bluetooth),
      print_server_(print_server),
      server_(MAXSI_WEB_PORT) {}

void WebConfigServer::begin() {
  server_.on("/", HTTP_GET, [this]() {
    if (!ensureAuthenticated()) return;
    server_.send_P(200, "text/html; charset=utf-8", kDashboardHtml);
  });
  server_.on("/api/status", HTTP_GET, [this]() {
    if (ensureAuthenticated()) handleStatus();
  });
  server_.on("/api/wifi", HTTP_POST, [this]() {
    if (ensureAuthenticated()) handleWifiSave();
  });
  server_.on("/api/printer", HTTP_POST, [this]() {
    if (ensureAuthenticated()) handlePrinterSave();
  });
  server_.on("/api/bluetooth/scan", HTTP_POST,
             [this]() {
               if (ensureAuthenticated()) handleBluetoothScan();
             });
  server_.on("/api/bluetooth/results", HTTP_GET,
             [this]() {
               if (ensureAuthenticated()) handleBluetoothResults();
             });
  server_.onNotFound([this]() {
    if (!ensureAuthenticated()) return;
    if (wifi_.accessPointActive()) {
      server_.sendHeader("Location", "http://192.168.4.1/", true);
      server_.send(302, "text/plain", "");
    } else {
      sendJsonMessage(404, false, "Endpoint tidak ditemukan");
    }
  });
  server_.begin();
  Serial.println("[Web] Dashboard aktif pada port 80");
}

void WebConfigServer::loop() {
  server_.handleClient();
  if (apply_after_ms_ != 0 &&
      static_cast<int32_t>(millis() - apply_after_ms_) >= 0) {
    apply_after_ms_ = 0;
    if (wifi_apply_pending_) {
      wifi_apply_pending_ = false;
      wifi_.applyConfiguration();
    }
    if (printer_apply_pending_) {
      printer_apply_pending_ = false;
      bluetooth_.applyConfiguration();
    }
  }
}

bool WebConfigServer::ensureAuthenticated() {
  if (server_.authenticate(MAXSI_WEB_USERNAME, MAXSI_WEB_PASSWORD)) {
    return true;
  }
  server_.requestAuthentication(DIGEST_AUTH, "MAXsi Print Server");
  return false;
}

void WebConfigServer::handleStatus() {
  String json;
  json.reserve(512);
  json = "{\"wifi\":{\"connected\":";
  json += wifi_.connected() ? "true" : "false";
  json += ",\"connecting\":";
  json += wifi_.connecting() ? "true" : "false";
  json += ",\"ssid\":\"" + jsonEscape(config_.wifiSsid()) + "\"";
  json += ",\"ip\":\"";
  json += wifi_.connected() ? WiFi.localIP().toString() : "";
  json += "\",\"ap\":";
  json += wifi_.accessPointActive() ? "true" : "false";
  json += ",\"ap_ssid\":\"" + jsonEscape(wifi_.accessPointSsid()) + "\"},";
  json += "\"bluetooth\":{\"connected\":";
  json += bluetooth_.connected() ? "true" : "false";
  json += ",\"connecting\":";
  json += bluetooth_.connecting() ? "true" : "false";
  json += ",\"name\":\"" + jsonEscape(config_.printerName()) + "\"";
  json += ",\"mac\":\"" + jsonEscape(config_.printerMac()) + "\"},";
  json += "\"print\":{\"busy\":";
  json += print_server_.busy() ? "true" : "false";
  json += ",\"queue\":" + String(print_server_.queueDepth());
  json += ",\"jobs\":" + String(print_server_.jobCount());
  json += ",\"last_ok\":";
  json += print_server_.lastJobOk() ? "true" : "false";
  json += ",\"last_result\":\"";
  json += jsonEscape(print_server_.lastResult()) + "\"},";
  json += "\"system\":{\"free_heap\":" + String(ESP.getFreeHeap());
  json += ",\"min_free_heap\":" + String(ESP.getMinFreeHeap());
  json += ",\"uptime\":" + String(millis() / 1000) + "}}";
  server_.send(200, "application/json", json);
}

void WebConfigServer::handleWifiSave() {
  const String ssid = server_.arg("ssid");
  const String password = server_.arg("password");
  if (!config_.saveWifi(ssid, password)) {
    sendJsonMessage(400, false, "SSID atau password tidak valid");
    return;
  }
  sendJsonMessage(200, true, "WiFi disimpan; perangkat sedang menghubungkan");
  wifi_apply_pending_ = true;
  apply_after_ms_ = millis() + 300;
}

void WebConfigServer::handlePrinterSave() {
  const String name = server_.arg("name");
  const String mac = server_.arg("mac");
  const String pin = server_.arg("pin");
  if (!mac.isEmpty() && !static_cast<bool>(BTAddress(mac))) {
    sendJsonMessage(400, false, "Format MAC address tidak valid");
    return;
  }
  if (!config_.savePrinter(name, mac, pin)) {
    sendJsonMessage(400, false, "Konfigurasi printer tidak valid");
    return;
  }
  sendJsonMessage(200, true, "Printer disimpan; koneksi sedang dicoba");
  printer_apply_pending_ = true;
  apply_after_ms_ = millis() + 300;
}

void WebConfigServer::handleBluetoothScan() {
  if (!bluetooth_.startScan()) {
    sendJsonMessage(409, false, "Scan sedang berjalan atau gagal dimulai");
    return;
  }
  sendJsonMessage(202, true, "Scan Bluetooth dimulai");
}

void WebConfigServer::handleBluetoothResults() {
  const auto devices = bluetooth_.scanResults();
  String json = "{\"scanning\":";
  json += bluetooth_.scanning() ? "true" : "false";
  json += ",\"devices\":[";
  for (size_t i = 0; i < devices.size(); ++i) {
    if (i > 0) {
      json += ',';
    }
    json += "{\"name\":\"" + jsonEscape(devices[i].name) + "\",\"mac\":\"";
    json += jsonEscape(devices[i].mac) + "\",\"rssi\":";
    json += String(devices[i].rssi) + "}";
  }
  json += "]}";
  server_.send(200, "application/json", json);
}

void WebConfigServer::sendJsonMessage(int status, bool ok,
                                      const String& message) {
  String json = "{\"ok\":";
  json += ok ? "true" : "false";
  json += ",\"message\":\"" + jsonEscape(message) + "\"}";
  server_.send(status, "application/json", json);
}

String WebConfigServer::jsonEscape(const String& value) {
  String escaped;
  escaped.reserve(value.length() + 8);
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    switch (c) {
      case '\\': escaped += "\\\\"; break;
      case '"': escaped += "\\\""; break;
      case '\n': escaped += "\\n"; break;
      case '\r': escaped += "\\r"; break;
      case '\t': escaped += "\\t"; break;
      default:
        if (static_cast<uint8_t>(c) >= 0x20) escaped += c;
    }
  }
  return escaped;
}

}  // namespace maxsi
