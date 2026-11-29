#pragma once

#include <Arduino.h>

static const char SETTINGS_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html lang="id">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>DeskBot / Setup</title>
  <style>
    :root{color-scheme:dark;--bg:#09111c;--panel:#101d2b;--panel2:#142638;--ink:#eaf4ff;--muted:#8ca4b8;--line:#27445a;--cyan:#52e1d0;--amber:#f7bd55;--red:#ff7777}
    body.light{color-scheme:light;--bg:#f5f8fc;--panel:#ffffff;--panel2:#e8eef3;--ink:#182330;--muted:#5c6c78;--line:#becdd7;--cyan:#007e70;--amber:#a76600;--red:#b32828}
    *{box-sizing:border-box}
    body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.5 ui-sans-serif,system-ui,-apple-system,"Segoe UI",sans-serif}
    body:before{content:"";position:fixed;inset:0;pointer-events:none;background:linear-gradient(90deg,transparent 49.8%,rgba(82,225,208,.035) 50%,transparent 50.2%),linear-gradient(0deg,transparent 49.8%,rgba(82,225,208,.035) 50%,transparent 50.2%);background-size:32px 32px}
    .wrap{max-width:860px;margin:0 auto;padding:28px 18px 42px;position:relative}
    header{display:flex;justify-content:space-between;gap:20px;align-items:end;border-bottom:1px solid var(--line);padding-bottom:18px;margin-bottom:18px}
    h1{font:700 clamp(28px,6vw,52px)/.95 ui-monospace,SFMono-Regular,Consolas,monospace;letter-spacing:-.08em;margin:0}
    .eyebrow{color:var(--cyan);font:11px ui-monospace,SFMono-Regular,Consolas,monospace;letter-spacing:.12em;margin-bottom:9px}
    .tag{color:var(--amber);font:12px ui-monospace,SFMono-Regular,Consolas,monospace;text-align:right}
    .intro{max-width:620px;color:var(--muted);margin:0 0 22px}
    .status{display:grid;grid-template-columns:repeat(3,1fr);gap:1px;background:var(--line);border:1px solid var(--line);margin-bottom:18px}
    .readout{background:var(--panel);padding:13px 14px;min-height:70px}
    .readout small{display:block;color:var(--muted);font:11px ui-monospace,SFMono-Regular,Consolas,monospace;margin-bottom:5px}
    .readout strong{font:16px ui-monospace,SFMono-Regular,Consolas,monospace;color:var(--cyan);word-break:break-word}
    form{display:grid;gap:14px}
    fieldset{border:1px solid var(--line);background:var(--panel);margin:0;padding:17px}
    legend{padding:0 8px;color:var(--amber);font:13px ui-monospace,SFMono-Regular,Consolas,monospace}
    .grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:13px 15px}
    label{display:grid;gap:6px;color:var(--muted);font-size:13px}
    input,select{width:100%;border:1px solid var(--line);background:var(--panel2);color:var(--ink);padding:10px 11px;border-radius:2px;font:14px ui-monospace,SFMono-Regular,Consolas,monospace;outline:none}
    input:focus,select:focus{border-color:var(--cyan);box-shadow:0 0 0 2px rgba(82,225,208,.16)}
    .checkgrid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:10px}
    .check{display:flex;align-items:center;gap:9px;color:var(--ink);background:var(--panel2);border:1px solid var(--line);padding:11px}
    .check input{width:auto;accent-color:var(--cyan)}
    .hint{color:var(--muted);font-size:12px;margin:11px 0 0}
    .warning{border-left:3px solid var(--red);padding:10px 12px;background:rgba(255,119,119,.08);color:#ffc4c4;font-size:12px}
    body.light .warning{color:#7a1c1c}
    .actions{display:flex;flex-wrap:wrap;align-items:center;gap:12px}
    button{border:0;background:var(--cyan);color:#06201f;padding:12px 16px;font:700 14px ui-monospace,SFMono-Regular,Consolas,monospace;cursor:pointer;border-radius:2px}
    button.secondary{background:var(--panel2);color:var(--cyan);border:1px solid var(--line)}
    button:hover{filter:brightness(1.08)}
    footer{color:var(--muted);font:11px ui-monospace,SFMono-Regular,Consolas,monospace;margin-top:18px}
    @media(max-width:620px){header{display:block}.tag{text-align:left;margin-top:14px}.status,.grid,.checkgrid{grid-template-columns:1fr}}
  </style>
</head>
<body class="{{THEME_CLASS}}">
  <main class="wrap">
    <header>
      <div><div class="eyebrow">DESKBOT / LOCAL CONTROL SURFACE</div><h1>Configure<br>your desk.</h1></div>
      <div class="tag">ST7735 · ESP32-WROOM<br>direct API mode</div>
    </header>
    <p class="intro">Pilih sumber data, simpan kredensial, lalu ESP32 mengambil data langsung dan menyusun dashboard ringkas pada layar 128×160.</p>

    <section class="status">
      <div class="readout"><small>mode</small><strong>{{MODE}}</strong></div>
      <div class="readout"><small>address</small><strong>{{IP}}</strong></div>
      <div class="readout"><small>firmware</small><strong>{{VERSION}}</strong></div>
    </section>

    <form method="post" action="/save">
      <fieldset>
        <legend>network</legend>
        <div class="grid">
          <label>Wi-Fi network<input name="ssid" value="{{SSID}}" autocomplete="off" required></label>
          <label>Wi-Fi password<input type="password" name="wifi_password" autocomplete="off" placeholder="leave empty to keep saved"></label>
        </div>
        <p class="hint">Jika masuk setup mode, sambungkan ke <b>{{AP_SSID}}</b> dengan password <b>{{AP_PASSWORD}}</b>, lalu buka <b>192.168.4.1</b>.</p>
      </fieldset>

      <fieldset>
        <legend>data sources</legend>
        <div class="grid">
          <label>YouTube channel ID / @handle<input name="youtube_channel" value="{{YT_CHANNEL}}" placeholder="@yourchannel or UC..." autocomplete="off"></label>
          <label>YouTube Data API key<input type="password" name="youtube_key" autocomplete="off" placeholder="{{YT_STATUS}} · leave empty to keep saved"></label>
          <label>OpenAI admin key<input type="password" name="openai_key" autocomplete="off" placeholder="{{AI_STATUS}} · leave empty to keep saved"></label>
          <label>Bridge token<input type="password" name="bridge_token" autocomplete="off" placeholder="{{BRIDGE_TOKEN}} · {{BRIDGE_STATUS}}"></label>
          <label>OTA password<input type="password" name="ota_password" autocomplete="off" placeholder="{{OTA_PASSWORD}} · {{OTA_STATUS}}"></label>
          <label>Currency<select name="currency"><option value="usd" {{CUR_USD}}>USD</option><option value="idr" {{CUR_IDR}}>IDR</option><option value="eur" {{CUR_EUR}}>EUR</option><option value="sgd" {{CUR_SGD}}>SGD</option></select></label>
        </div>
        <p class="warning">Direct mode menyimpan API key di NVS ESP32 dan memakai TLS tanpa certificate pinning. Bridge token melindungi endpoint telemetry; OTA password melindungi update jaringan. Gunakan hanya pada LAN yang dipercaya.</p>
      </fieldset>

      <fieldset>
        <legend>weather + time</legend>
        <div class="grid">
          <label>Latitude<input type="number" step="0.000001" name="latitude" value="{{LAT}}" required></label>
          <label>Longitude<input type="number" step="0.000001" name="longitude" value="{{LON}}" required></label>
          <label>POSIX timezone<input name="timezone" value="{{TZ}}" placeholder="WIB-7" required></label>
          <label>Refresh interval (seconds)<input type="number" min="60" max="3600" name="refresh" value="{{REFRESH}}" required></label>
        </div>
        <div class="actions" style="margin-top:13px"><button class="secondary" type="button" onclick="locate()">Use browser location</button><span id="geo" class="hint">atau isi koordinat manual.</span></div>
        <p class="hint">Weather memakai Open-Meteo. Browser location dapat diblokir pada HTTP lokal; jika demikian pakai koordinat manual.</p>
      </fieldset>

      <fieldset>
        <legend>interaction</legend>
        <div class="grid">
          <label>Page order<input name="page_order" value="{{PAGE_ORDER}}" pattern="[0-9 ]+" required></label>
          <label>Focus work minutes<input type="number" min="1" max="120" name="focus_work" value="{{FOCUS_WORK}}" required></label>
          <label>Focus break minutes<input type="number" min="1" max="60" name="focus_break" value="{{FOCUS_BREAK}}" required></label>
          <label>Idle timeout seconds<input type="number" min="0" max="3600" name="screensaver_seconds" value="{{SCREENSAVER_SECONDS}}" required></label>
          <label>Screensaver mode<select name="screensaver_mode"><option value="clock" {{SCREEN_MODE_CLOCK}}>Digital clock</option><option value="eyes" {{SCREEN_MODE_EYES}}>Dasai Mochi face gallery</option><option value="mochi_clock" {{SCREEN_MODE_MOCHI_CLOCK}}>Mochi faces + time/date</option></select></label>
          <label id="clock-style-control">Clock style<select name="clock_style"><option value="modern" {{CLOCK_STYLE_MODERN}}>Modern large digits</option><option value="segment" {{CLOCK_STYLE_SEGMENT}}>Seven-segment LED</option><option value="terminal" {{CLOCK_STYLE_TERMINAL}}>Terminal / system</option><option value="flip" {{CLOCK_STYLE_FLIP}}>Split-flap retro</option></select></label>
          <label>Theme<select name="theme"><option value="dark" {{THEME_DARK}}>Dark mode</option><option value="light" {{THEME_LIGHT}}>Light mode</option></select></label>
        </div>
        <p class="hint">Page code: 0 home, 1 BTC, 2 YouTube, 3 OpenAI, 4 weather, 5 system, 6 focus, 7 desk pet, 8 remote, 9 notice. TTP223 tap advances; hold on Focus starts/stops timer. Digital clock styles: modern, seven-segment LED, terminal, or split-flap retro. Mochi gallery cycles 24 faces; Mochi + time/date adds clock below and removes wake hint. Theme applies to web UI and LCD after restart. Set idle timeout to 0 to disable screensaver.</p>
      </fieldset>
      <fieldset>
        <legend>dashboard rows</legend>
        <div class="grid">
          <label>Backlight brightness<input type="number" min="10" max="255" name="brightness" value="{{BRIGHTNESS}}" required></label>
        </div>
        <div class="checkgrid">
          <label class="check"><input type="checkbox" name="show_btc" {{SHOW_BTC}}> Bitcoin price</label>
          <label class="check"><input type="checkbox" name="show_youtube" {{SHOW_YOUTUBE}}> YouTube stats</label>
          <label class="check"><input type="checkbox" name="show_ai" {{SHOW_AI}}> OpenAI daily cost</label>
          <label class="check"><input type="checkbox" name="show_weather" {{SHOW_WEATHER}}> Weather</label>
          <label class="check"><input type="checkbox" name="show_system" {{SHOW_SYSTEM}}> ESP32 health</label>
          <label class="check"><input type="checkbox" name="show_focus" {{SHOW_FOCUS}}> Pomodoro focus</label>
          <label class="check"><input type="checkbox" name="show_pet" {{SHOW_PET}}> Desk pet</label>
          <label class="check"><input type="checkbox" name="show_remote" {{SHOW_REMOTE}}> PC / AI / room bridge</label>
          <label class="check"><input type="checkbox" name="show_notice" {{SHOW_NOTICE}}> Notifications</label>
          <label class="check"><input type="checkbox" name="show_screensaver" {{SHOW_SCREENSAVER}}> Enable screensaver</label>
        </div>
        <p class="hint">Screensaver default: digital clock. Choose Robot eyes or Digital clock above. Layout fixed compact: clock selalu tampil, baris aktif disusun otomatis agar tetap terbaca.</p>
      </fieldset>

      <div class="actions"><button type="submit">Save changes &amp; restart</button><button id="restart" class="secondary" type="button" onclick="restartDevice()">Restart device</button></div>
    </form>
    <form method="post" action="/ota" enctype="multipart/form-data" id="ota-form" onsubmit="uploadFirmware(event)">
      <fieldset>
        <legend>firmware OTA</legend>
        <div class="grid">
          <label>Firmware binary<input type="file" name="firmware" accept=".bin" required></label>
          <label>OTA upload password<input type="password" name="ota_upload_password" autocomplete="off" placeholder="required if OTA password is saved"></label>
        </div>
        <div class="actions"><button type="submit" id="ota-upload">Upload firmware OTA</button><span id="ota-status" class="hint">Upload matching firmware.bin; DeskBot restarts after validation.</span></div>
        <p class="warning">Web OTA runs over HTTP on the LAN. Set an OTA password before exposing DeskBot to an untrusted network.</p>
      </fieldset>
    </form>
    <footer>DeskBot firmware · {{AP_SSID}} · configuration stays on device</footer>
  </main>
  <script>
    async function uploadFirmware(event){
      event.preventDefault();
      const form=event.target;
      const button=document.getElementById('ota-upload');
      const status=document.getElementById('ota-status');
      button.disabled=true;
      button.textContent='Uploading…';
      status.textContent='Writing firmware to OTA partition…';
      try{
        const response=await fetch('/ota',{
          method:'POST',
          headers:{'X-DeskBot-OTA-Password':form.elements.ota_upload_password.value},
          body:new FormData(form)
        });
        status.textContent=await response.text();
        if(response.ok) button.textContent='Restarting…';
        else {button.disabled=false;button.textContent='Upload firmware OTA';}
      }catch(error){
        status.textContent='Upload submitted; check DeskBot status after restart.';
      }
    }
    function toggleClockStyle(){
      const mode=document.querySelector('[name=screensaver_mode]').value;
      document.getElementById('clock-style-control').style.display=mode==='clock'?'grid':'none';
    }
    document.querySelector('[name=screensaver_mode]').addEventListener('change',toggleClockStyle);
    toggleClockStyle();
    function locate(){
      const out=document.getElementById('geo');
      if(!navigator.geolocation){out.textContent='Browser tidak mendukung geolocation.';return;}
      out.textContent='Mencari lokasi…';
      navigator.geolocation.getCurrentPosition(function(p){
        document.querySelector('[name=latitude]').value=p.coords.latitude.toFixed(6);
        document.querySelector('[name=longitude]').value=p.coords.longitude.toFixed(6);
        out.textContent='Koordinat terisi dari browser.';
      },function(){out.textContent='Gagal membaca lokasi; isi latitude/longitude manual.';});
    }
    function restartDevice(){
      const button=document.getElementById('restart');
      button.disabled=true;
      button.textContent='Restarting…';
      fetch('/restart',{method:'POST'}).catch(function(){});
    }
</script>
</body>
</html>
)HTML";
