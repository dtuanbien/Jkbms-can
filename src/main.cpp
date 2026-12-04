
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <Preferences.h>
#include "driver/twai.h"

// Cấu hình Wi-Fi
const char* WIFI_SSID = "TUAN BIEN";
const char* WIFI_PASS = "76767676";

// Chân giao tiếp phần cứng
#define BMS_RX_PIN 16
#define BMS_TX_PIN 17
#define INV_RX_PIN 26
#define INV_TX_PIN 27
#define CAN_TX_PIN GPIO_NUM_4
#define CAN_RX_PIN GPIO_NUM_5

HardwareSerial BmsSerial(1);
HardwareSerial InvSerial(2);
WebServer server(80);
Preferences prefs;

// Biến lưu thông số cài đặt
float cfg_chg_volt = 28.4;
float cfg_dis_volt = 25.0;
float cfg_chg_curr = 70.0;
float cfg_dis_curr = 75.0;

// Biến dữ liệu thời gian thực JK-BMS
float bms_volt = 26.40;
float bms_curr = 0.0;
int bms_soc = 50;
float bms_temp = 25.0;
float bms_mos_temp = 25.0;
int bms_delta_mv = 5;
bool bms_online = false;

// Biến dữ liệu thời gian thực Biến tần Senergy
int inv_pv_w = 0;
float inv_pv_v = 0.0;
float inv_pv_a = 0.0;
int inv_grid_w = 0;
float inv_grid_v = 230.0;
float inv_grid_hz = 50.0;
int inv_load_w = 0;
float inv_load_a = 0.0;
int inv_ups_w = 0;
float inv_temp = 35.0;
float today_grid_kwh = 0.0;
float today_load_kwh = 0.0;

// Giao diện Web HTML (Nền tối, sơ đồ dòng chảy, bỏ nút Sạc AC & tiêu đề thừa)
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Senergy 4kW & JK-BMS</title>
<style>
  * { box-sizing: border-box; margin: 0; padding: 0; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; }
  body { background: #0b1320; color: #e2e8f0; padding: 12px; max-width: 520px; margin: auto; }
  .header { display: flex; justify-content: space-between; align-items: center; background: #131f33; padding: 12px 16px; border-radius: 14px; margin-bottom: 12px; border: 1px solid #1e293b; }
  .header h1 { font-size: 16px; font-weight: 700; color: #38bdf8; letter-spacing: 0.5px; }
  .badge { font-size: 12px; padding: 4px 10px; border-radius: 20px; background: #064e3b; color: #34d399; font-weight: 600; }
  .badge.off { background: #7f1d1d; color: #fca5a5; }
  .card { background: #131f33; border-radius: 16px; padding: 14px; margin-bottom: 12px; border: 1px solid #1e293b; box-shadow: 0 4px 15px rgba(0,0,0,0.3); }
  .flow-grid { display: grid; grid-template-columns: 1fr 80px 1fr; gap: 8px; align-items: center; text-align: center; }
  .box { background: #0f172a; border: 1px solid #26354d; border-radius: 12px; padding: 10px 6px; }
  .box.pv { border-color: #10b981; grid-column: 1 / 4; max-width: 220px; margin: 0 auto 6px auto; width: 100%; }
  .box.grid { border-color: #ef4444; }
  .box.load { border-color: #f59e0b; }
  .box.bat { border-color: #3b82f6; grid-column: 1 / 4; margin-top: 6px; display: flex; justify-content: space-around; align-items: center; padding: 12px; }
  .val-big { font-size: 18px; font-weight: 700; color: #fff; }
  .val-sub { font-size: 11px; color: #94a3b8; margin-top: 2px; }
  .lbl { font-size: 10px; text-transform: uppercase; color: #64748b; font-weight: 700; margin-top: 4px; }
  .inv-icon { background: #1e293b; border: 2px solid #38bdf8; border-radius: 10px; padding: 10px 4px; font-size: 11px; font-weight: 700; color: #38bdf8; }
  .bat-ring { width: 74px; height: 74px; border-radius: 50%; border: 5px solid #10b981; display: flex; flex-direction: column; justify-content: center; align-items: center; background: #0b1320; }
  .bat-ring span { font-size: 18px; font-weight: 800; color: #10b981; }
  .bat-ring small { font-size: 10px; color: #94a3b8; }
  .ctrl-row { display: flex; justify-content: space-between; align-items: center; margin-bottom: 10px; font-size: 13px; }
  .ctrl-row input { width: 80px; background: #0f172a; border: 1px solid #334155; color: #fff; padding: 6px; border-radius: 8px; text-align: center; font-weight: 600; }
  .btn { width: 100%; background: #0284c7; color: #fff; border: none; padding: 10px; border-radius: 10px; font-weight: 700; font-size: 14px; cursor: pointer; }
  .btn:active { background: #0369a1; }
  .ota-box { display: flex; gap: 8px; margin-top: 8px; }
  .ota-box input[type=file] { flex: 1; font-size: 12px; color: #94a3b8; }
</style>
</head>
<body>
  <div class="header">
    <h1>SENERGY 4KW HYBRID</h1>
    <span id="bms_st" class="badge">● Trực tiếp</span>
  </div>

  <div class="card">
    <div class="flow-grid">
      <div class="box pv">
        <div class="val-big" style="color:#34d399"><span id="pv_w">0</span> W</div>
        <div class="val-sub"><span id="pv_v">0.0</span> V | <span id="pv_a">0.0</span> A</div>
        <div class="lbl">Giàn Pin Mặt Trời</div>
      </div>

      <div class="box grid">
        <div class="val-big" style="color:#f87171"><span id="grid_w">0</span> W</div>
        <div class="val-sub"><span id="grid_v">230</span>V • <span id="grid_hz">50.0</span>Hz</div>
        <div class="lbl">Điện Lưới</div>
      </div>

      <div class="inv-icon">
        SENERGY<br>4.0 kW<br><span style="color:#fbbf24" id="inv_t">35°C</span>
      </div>

      <div class="box load">
        <div class="val-big" style="color:#fbbf24"><span id="load_w">0</span> W</div>
        <div class="val-sub"><span id="load_a">0.0</span> A • UPS <span id="ups_w">0</span>W</div>
        <div class="lbl">Tải Tiêu Thụ</div>
      </div>

      <div class="box bat">
        <div style="text-align:left">
          <div class="val-big" style="color:#60a5fa"><span id="bat_w">0</span> W</div>
          <div class="val-sub">Áp: <b style="color:#fff" id="bat_v">26.40</b> V</div>
          <div class="val-sub">Dòng: <b style="color:#fff" id="bat_a">0.0</b> A</div>
          <div class="val-sub">Lệch cell: <b style="color:#34d399" id="delta_mv">5</b> mV</div>
        </div>
        <div class="bat-ring">
          <span id="bat_soc">50%</span>
          <small>280Ah</small>
        </div>
        <div style="text-align:right">
          <div class="val-sub">Nhiệt pin: <b style="color:#fff" id="bat_t">25.0</b>°C</div>
          <div class="val-sub">MOS: <b style="color:#fff" id="mos_t">25.0</b>°C</div>
          <div class="val-sub">Còn lại: <b style="color:#38bdf8" id="rem_kwh">3.6</b> kWh</div>
        </div>
      </div>
    </div>
  </div>

  <div class="card">
    <div style="font-size:13px; font-weight:700; color:#38bdf8; margin-bottom:10px;">CÀI ĐẶT GIAO TIẾP PIN (CAN PYLONTECH)</div>
    <div class="ctrl-row"><span>1. Điện áp sạc đầy (V):</span><input type="number" step="0.1" id="in_cv" value="28.4"></div>
    <div class="ctrl-row"><span>2. Điện áp ngắt xả (V):</span><input type="number" step="0.1" id="in_dv" value="25.0"></div>
    <div class="ctrl-row"><span>3. Dòng sạc tối đa (A):</span><input type="number" step="1" id="in_cc" value="70"></div>
    <div class="ctrl-row"><span>4. Dòng xả tối đa (A):</span><input type="number" step="1" id="in_dc" value="75"></div>
    <button class="btn" onclick="saveCfg()">LƯU CÀI ĐẶT</button>
  </div>

  <div class="card">
    <div style="font-size:12px; font-weight:700; color:#94a3b8;">CẬP NHẬT FIRMWARE (OTA)</div>
    <form method="POST" action="/update" enctype="multipart/form-data" class="ota-box">
      <input type="file" name="update" accept=".bin" required>
      <button type="submit" class="btn" style="width:90px; padding:6px;">Nạp</button>
    </form>
  </div>

<script>
  function loadData() {
    fetch('/api/data').then(r => r.json()).then(d => {
      document.getElementById('pv_w').innerText = d.pv_w;
      document.getElementById('pv_v').innerText = d.pv_v.toFixed(1);
      document.getElementById('pv_a').innerText = d.pv_a.toFixed(1);
      document.getElementById('grid_w').innerText = d.grid_w;
      document.getElementById('grid_v').innerText = d.grid_v.toFixed(0);
      document.getElementById('grid_hz').innerText = d.grid_hz.toFixed(2);
      document.getElementById('load_w').innerText = d.load_w;
      document.getElementById('load_a').innerText = d.load_a.toFixed(1);
      document.getElementById('ups_w').innerText = d.ups_w;
      document.getElementById('inv_t').innerText = d.inv_t.toFixed(0) + '°C';
      document.getElementById('bat_v').innerText = d.bat_v.toFixed(2);
      document.getElementById('bat_a').innerText = d.bat_a.toFixed(1);
      document.getElementById('bat_w').innerText = Math.round(d.bat_v * d.bat_a);
      document.getElementById('bat_soc').innerText = d.bat_soc + '%';
      document.getElementById('bat_t').innerText = d.bat_t.toFixed(1);
      document.getElementById('mos_t').innerText = d.mos_t.toFixed(1);
      document.getElementById('delta_mv').innerText = d.delta_mv;
      document.getElementById('rem_kwh').innerText = (7.16 * d.bat_soc / 100.0).toFixed(1);
      let st = document.getElementById('bms_st');
      st.innerText = d.bms_ok ? '● JK-BMS Online' : '● Chờ JK-BMS';
      st.className = d.bms_ok ? 'badge' : 'badge off';
    });
  }
  function saveCfg() {
    let url = `/api/save?cv=${document.getElementById('in_cv').value}&dv=${document.getElementById('in_dv').value}&cc=${document.getElementById('in_cc').value}&dc=${document.getElementById('in_dc').value}`;
    fetch(url).then(() => alert('Đã lưu thông số xuống ESP32!'));
  }
  fetch('/api/cfg').then(r => r.json()).then(c => {
    document.getElementById('in_cv').value = c.cv;
    document.getElementById('in_dv').value = c.dv;
    document.getElementById('in_cc').value = c.cc;
    document.getElementById('in_dc').value = c.dc;
  });
  setInterval(loadData, 2000);
  loadData();
</script>
</body>
</html>
)rawliteral";

// Khởi tạo CANBUS 500kbps
void setupCAN() {
  twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX_PIN, CAN_RX_PIN, TWAI_MODE_NORMAL);
  twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  if (twai_driver_install(&g_config, &t_config, &f_config) == ESP_OK) {
    twai_start();
  }
}

