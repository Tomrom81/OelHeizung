// Mitschreiben im PSRAM und Webseite fuer oelofen-inbetriebnahme.yaml ab V0.8.
// Die Webseite zeigt nur an. Ueber WLAN laesst sich kein Relais schalten.
// Seiten: /  /daten.json  /verlauf.json  /messung.csv, Update siehe update_wlan.h
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>

namespace mess {

static const int16_t KEIN_WERT = INT16_MIN;

struct Satz {
  uint32_t laufzeit;      // s seit Start
  int16_t brennkorb, rauchrohr;  // 0,1 Grad C, KEIN_WERT bei Fehler
  uint16_t strom;         // 0,1 mV effektiv
  uint8_t status[3];      // tc::Status, tc::Status, strom::Status
  uint8_t bits;           // Bit 0-3 K1-K4, Bit 4 Testsignal
};

inline int16_t zehntel(float t) { return (int16_t) std::lround(t * 10); }

// Zahl mit einer Nachkommastelle, leer bei fehlendem Wert
inline int zahl(char *z, size_t g, int v, bool gueltig, char komma) {
  if (!gueltig) return snprintf(z, g, "%s", "");
  const int b = v < 0 ? -v : v;
  return snprintf(z, g, "%s%d%c%d", v < 0 ? "-" : "", b / 10, komma, b % 10);
}

static const char *const CSV_KOPF =
    "\xEF\xBB\xBFZeit;Laufzeit_s;Brennkorb_C;Rauchrohr_C;Strom_mV;K1;K2;K3;K4;Testsignal;Status_TC1;Status_TC2;Status_Strom\r\n";

// start = Unixzeit beim Einschalten, 0 = Uhrzeit unbekannt
inline int csv_zeile(const Satz &s, int64_t start, char *z, size_t g) {
  char zeit[24] = "", a[12], b[12], c[12];
  if (start > 0) {
    const time_t t = start + s.laufzeit;
    struct tm l;
    localtime_r(&t, &l);
    strftime(zeit, sizeof(zeit), "%Y-%m-%d %H:%M:%S", &l);
  }
  zahl(a, sizeof(a), s.brennkorb, s.brennkorb != KEIN_WERT, ',');
  zahl(b, sizeof(b), s.rauchrohr, s.rauchrohr != KEIN_WERT, ',');
  zahl(c, sizeof(c), s.strom, true, ',');
  return snprintf(z, g, "%s;%u;%s;%s;%s;%d;%d;%d;%d;%d;%d;%d;%d\r\n", zeit, (unsigned) s.laufzeit, a, b, c, s.bits & 1,
                  s.bits >> 1 & 1, s.bits >> 2 & 1, s.bits >> 3 & 1, s.bits >> 4 & 1, s.status[0], s.status[1], s.status[2]);
}

inline int json_satz(const Satz &s, char *z, size_t g) {
  char a[12], b[12], c[12];
  zahl(a, sizeof(a), s.brennkorb, true, '.');
  zahl(b, sizeof(b), s.rauchrohr, true, '.');
  zahl(c, sizeof(c), s.strom, true, '.');
  return snprintf(z, g, "[%u,%s,%s,%s,%d]", (unsigned) s.laufzeit, s.brennkorb == KEIN_WERT ? "null" : a,
                  s.rauchrohr == KEIN_WERT ? "null" : b, c, s.bits);
}

static const char SEITE[] = R"HTML(<!DOCTYPE html><html lang="de"><head><meta charset="utf-8"><title>Ölofen Messwerte</title>
<meta name="viewport" content="width=device-width,initial-scale=1"><style>
:root{color-scheme:light dark}*{box-sizing:border-box}
body{margin:0;font:17px/1.45 system-ui,sans-serif;background:light-dark(#fff,#12161d);color:light-dark(#15181d,#eceff4)}
header{background:#b91c1c;color:#fff;padding:12px 16px}h1{font-size:22px;margin:0}header p{margin:2px 0 0}
main{max-width:900px;margin:auto;padding:16px}
.w{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:16px}.w b{display:block;font-size:30px;line-height:1.2}
.r{display:flex;gap:8px;margin:18px 0}.r span{flex:1;text-align:center;padding:8px 4px;border-radius:6px;background:light-dark(#e2e6ec,#2b333f)}
.r .e{background:#ff9600;color:#000;font-weight:600}
canvas{width:100%;height:260px;display:block}.l{display:flex;gap:16px;flex-wrap:wrap;margin:6px 0 18px}.l i{display:inline-block;width:22px;height:5px;margin-right:6px;vertical-align:middle}
a.k{display:inline-block;background:#1d4ed8;color:#fff;padding:12px 18px;border-radius:6px;text-decoration:none}small{opacity:.75}
</style></head><body><header><h1>Ölofen: Messwerte</h1><p>Tischaufbau ohne 230 V. Von hier lässt sich nichts schalten.</p></header><main>
<div class="w"><div>Brennkorb<b id="a">–</b><small id="sa"></small></div><div>Rauchrohr<b id="b">–</b><small id="sb"></small></div><div>Strom<b id="c">–</b><small id="sc"></small></div></div>
<div class="r" id="r"></div><canvas id="g"></canvas>
<div class="l"><span><i style="background:#e4572e"></i>Brennkorb °C</span><span><i style="background:#2a9d8f"></i>Rauchrohr °C</span><span>letzte Stunde</span></div>
<p><a class="k" href="/messung.csv" download>Messwerte als CSV laden</a></p><p><small id="f"></small></p>
<p><small>Die Werte liegen im Arbeitsspeicher und sind nach einem Neustart weg. Vorher herunterladen.</small></p><p><a href="/update">Firmware-Update</a></p></main><script>
const $=i=>document.getElementById(i),TS=['nicht angeschlossen','','Fühler offen','Kurzschluss gegen GND','Kurzschluss gegen 3,3 V'],
SS=['nicht angeschlossen','','Mitte falsch','übersteuert','ADC-Fehler'],z=(v,n)=>v.toFixed(n).replace('.',',');let h=[];
function mal(){const c=$('g'),w=c.clientWidth,H=260,d=devicePixelRatio||1;c.width=w*d;c.height=H*d;const x=c.getContext('2d');x.scale(d,d);
const v=h.flatMap(p=>[p[1],p[2]]).filter(y=>y!==null);x.font='13px system-ui';x.fillStyle=getComputedStyle(document.body).color;
if(v.length<2){x.fillText('Noch kein Verlauf',10,24);return}
let lo=Math.floor(Math.min(...v)/5)*5-5,hi=Math.ceil(Math.max(...v)/5)*5+5;const t1=h[h.length-1][0],t0=Math.max(h[0][0],t1-3600),sp=Math.max(t1-t0,60);
const X=t=>46+(w-56)*(t-t0)/sp,Y=y=>10+(H-34)*(hi-y)/(hi-lo);x.lineWidth=1;
for(let i=0;i<5;i++){const y=lo+(hi-lo)*i/4;x.globalAlpha=.25;x.strokeStyle=x.fillStyle;x.beginPath();x.moveTo(46,Y(y));x.lineTo(w-10,Y(y));x.stroke();x.globalAlpha=1;x.fillText(Math.round(y)+'°',8,Y(y)+4)}
x.fillText('vor '+Math.round(sp/60)+' min',46,H-6);x.textAlign='right';x.fillText('jetzt',w-10,H-6);x.textAlign='left';x.lineWidth=2.5;
[[1,'#e4572e'],[2,'#2a9d8f']].forEach(([i,f])=>{x.strokeStyle=f;x.beginPath();let an=0;h.forEach(p=>{if(p[0]<t0||p[i]===null){an=0;return}an?x.lineTo(X(p[0]),Y(p[i])):x.moveTo(X(p[0]),Y(p[i]));an=1});x.stroke()})}
async function neu(){try{const j=await(await fetch('/daten.json',{cache:'no-store'})).json();if(!j.w){$('f').textContent='Noch keine Messwerte';return}
const p=j.w;if(h.length&&p[0]<h[h.length-1][0])h=[];if(!h.length||p[0]>h[h.length-1][0])h.push(p);while(h.length&&h[0][0]<p[0]-3600)h.shift();
$('a').textContent=p[1]===null?'–':z(p[1],1)+' °C';$('b').textContent=p[2]===null?'–':z(p[2],1)+' °C';$('sa').textContent=TS[j.s[0]];$('sb').textContent=TS[j.s[1]];
const so=j.s[2]===1||j.s[2]===3;$('c').textContent=so?Math.round(p[3]/j.f)+' mA':'–';$('sc').textContent=SS[j.s[2]]||z(p[3],1)+' mV'+(p[4]&16?', Testsignal':'');
$('r').innerHTML=[0,1,2,3].map(i=>'<span class="'+(p[4]>>i&1?'e':'')+'">K'+(i+1)+' '+(p[4]>>i&1?'EIN':'aus')+'</span>').join('');
const s=p[0];$('f').textContent=j.v+' · läuft seit '+Math.floor(s/3600)+' h '+Math.floor(s/60)%60+' min · Start: '+j.n+' · '+j.a+' von '+j.m+' Messwerten gespeichert'+(j.z?'':' · Uhrzeit unbekannt');mal()}
catch(e){$('f').textContent='Keine Verbindung zum ESP32'}}
(async()=>{try{h=await(await fetch('/verlauf.json')).json()}catch(e){}await neu();setInterval(neu,2000)})();addEventListener('resize',mal);
</script></body></html>)HTML";

}  // namespace mess

#ifdef ESP_PLATFORM
#include <string>
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include "strom_messen.h"
#include "update_wlan.h"

namespace mess {

static Satz *ring = nullptr;
static uint32_t platz = 0, gesamt = 0;  // gesamt = je geschriebene Saetze
static SemaphoreHandle_t schloss = nullptr;
static httpd_handle_t server = nullptr;
static const char *version = "";
static char neustart[40] = "";

inline void vorbereiten(const char *v) {
  version = v;
  schloss = xSemaphoreCreateMutex();
  platz = 24 * 3600;
  ring = static_cast<Satz *>(heap_caps_malloc(platz * sizeof(Satz), MALLOC_CAP_SPIRAM));
  if (ring == nullptr) {  // ohne PSRAM: 10 Minuten
    platz = 600;
    ring = static_cast<Satz *>(malloc(platz * sizeof(Satz)));
    if (ring == nullptr) platz = 0;
  }
}

inline void schreiben(const Satz &s) {
  if (platz == 0) return;
  xSemaphoreTake(schloss, portMAX_DELAY);
  ring[gesamt % platz] = s;
  gesamt++;
  xSemaphoreGive(schloss);
}

// Kopiert bis zu n Saetze ab laufender Nummer nr. nr wird vorgezogen, falls die alten schon ueberschrieben sind.
inline int holen(uint32_t &nr, Satz *ziel, int n) {
  int k = 0;
  xSemaphoreTake(schloss, portMAX_DELAY);
  if (platz && gesamt > platz && nr < gesamt - platz) nr = gesamt - platz;
  while (k < n && nr < gesamt) ziel[k++] = ring[nr++ % platz];
  xSemaphoreGive(schloss);
  return k;
}

inline int64_t startzeit() {
  const time_t t = ::time(nullptr);
  return t > 1700000000 ? (int64_t) t - (int64_t) (esp_timer_get_time() / 1000000) : 0;
}

inline esp_err_t seite(httpd_req_t *r) {
  httpd_resp_set_type(r, "text/html; charset=utf-8");
  return httpd_resp_send(r, SEITE, HTTPD_RESP_USE_STRLEN);
}

inline esp_err_t daten(httpd_req_t *r) {
  char z[320], w[80] = "null";
  Satz s = {};
  uint32_t nr = gesamt ? gesamt - 1 : 0;
  if (holen(nr, &s, 1)) json_satz(s, w, sizeof(w));
  snprintf(z, sizeof(z), "{\"w\":%s,\"s\":[%d,%d,%d],\"f\":%.2f,\"v\":\"%s\",\"n\":\"%s\",\"a\":%u,\"m\":%u,\"z\":%d}", w, s.status[0],
           s.status[1], s.status[2], strom::MV_JE_MA, version, neustart, (unsigned) std::min(gesamt, platz), (unsigned) platz,
           startzeit() > 0);
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_send(r, z, HTTPD_RESP_USE_STRLEN);
}

// Letzte Stunde, jeder 6. Wert
inline esp_err_t verlauf(httpd_req_t *r) {
  httpd_resp_set_type(r, "application/json");
  std::string aus = "[";
  uint32_t nr = gesamt > 3600 ? gesamt - 3600 : 0;
  bool erster = true;
  Satz s;
  char z[80];
  while (holen(nr, &s, 1)) {
    nr += 5;
    json_satz(s, z, sizeof(z));
    if (!erster) aus += ',';
    erster = false;
    aus += z;
    if (aus.size() > 1000) {
      if (httpd_resp_send_chunk(r, aus.data(), aus.size()) != ESP_OK) return ESP_FAIL;
      aus.clear();
    }
  }
  aus += ']';
  if (httpd_resp_send_chunk(r, aus.data(), aus.size()) != ESP_OK) return ESP_FAIL;
  return httpd_resp_send_chunk(r, nullptr, 0);
}

inline esp_err_t csv(httpd_req_t *r) {
  httpd_resp_set_type(r, "text/csv; charset=utf-8");
  httpd_resp_set_hdr(r, "Content-Disposition", "attachment; filename=\"oelofen-messung.csv\"");
  const int64_t start = startzeit();
  std::string aus = CSV_KOPF;
  aus.reserve(3000);
  Satz s[16];
  char z[128];
  uint32_t nr = 0;
  const uint32_t ende = gesamt;
  int n;
  while (nr < ende && (n = holen(nr, s, 16)) > 0) {
    for (int i = 0; i < n; i++) {
      csv_zeile(s[i], start, z, sizeof(z));
      aus += z;
    }
    if (aus.size() > 1500) {
      if (httpd_resp_send_chunk(r, aus.data(), aus.size()) != ESP_OK) return ESP_FAIL;
      aus.clear();
    }
  }
  if (!aus.empty() && httpd_resp_send_chunk(r, aus.data(), aus.size()) != ESP_OK) return ESP_FAIL;
  return httpd_resp_send_chunk(r, nullptr, 0);
}

// Erst aufrufen, wenn das Netzwerk laeuft. Der Server arbeitet auf Kern 0, die Steuerung auf Kern 1.
inline void server_starten() {
  if (server != nullptr) return;
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.core_id = 0;
  c.task_priority = 1;
  c.stack_size = 8192;
  c.lru_purge_enable = true;
  c.max_uri_handlers = 12;
  if (httpd_start(&server, &c) != ESP_OK) { server = nullptr; return; }
  const httpd_uri_t u[] = {{"/", HTTP_GET, seite, nullptr}, {"/daten.json", HTTP_GET, daten, nullptr},
                           {"/verlauf.json", HTTP_GET, verlauf, nullptr}, {"/messung.csv", HTTP_GET, csv, nullptr}};
  for (const auto &x : u) httpd_register_uri_handler(server, &x);
  upd::version = version;
  upd::anmelden(server);
}

}  // namespace mess
#endif
