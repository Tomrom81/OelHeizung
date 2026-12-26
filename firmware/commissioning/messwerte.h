// Mitschreiben im PSRAM und im Flash, Webseite mit Diagramm, fuer oelofen-inbetriebnahme.yaml ab V1.0.
// Ueber WLAN laesst sich kein Relais schalten. Einzige Eingabe ist eine Markierung im Diagramm.
// Seiten: /  /daten.json  /verlauf.json?s=Sekunden  /messung.csv?h=Stunden (0 = alles)  /marke?c=Nr, Update siehe update_wlan.h
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include "protokoll.h"
#include "verlauf.h"

namespace mess {

static const char *const MARKE[] = {"", "Neustart", "Zündung", "Flamme an", "Großbrand", "Flamme aus", "Notiz"};
static const int MARKEN = 7;

inline int16_t zehntel(float t) { return (int16_t) std::lround(t * 10); }

// Zahl mit einer Nachkommastelle, leer bei fehlendem Wert
inline int zahl(char *z, size_t g, int v, bool gueltig, char komma) {
  if (!gueltig) return snprintf(z, g, "%s", "");
  const int b = v < 0 ? -v : v;
  return snprintf(z, g, "%s%d%c%d", v < 0 ? "-" : "", b / 10, komma, b % 10);
}

static const char *const CSV_KOPF =
    "\xEF\xBB\xBFZeit;Uhrzeit_sicher;Brennkorb_C;Rauchrohr_C;Strom_mV;K1;K2;K3;K4;Testsignal;S1;S2;CO_Status;Ereignis;Status_TC1;"
    "Status_TC2;Status_Strom\r\n";

inline int csv_zeile(const Satz &s, char *z, size_t g) {
  char zeit[24], a[12], b[12], c[12];
  const time_t t = s.zeit;
  struct tm l;
  localtime_r(&t, &l);
  strftime(zeit, sizeof(zeit), "%Y-%m-%d %H:%M:%S", &l);
  zahl(a, sizeof(a), s.brennkorb, s.brennkorb != KEIN_WERT, ',');
  zahl(b, sizeof(b), s.rauchrohr, s.rauchrohr != KEIN_WERT, ',');
  zahl(c, sizeof(c), s.strom, true, ',');
  const int k = s.bits;
  return snprintf(z, g, "%s;%d;%s;%s;%s;%d;%d;%d;%d;%d;%d;%d;%d;%s;%d;%d;%d\r\n", zeit, !(k & GESCHAETZT), a, b, c, k & 1, k >> 1 & 1,
                  k >> 2 & 1, k >> 3 & 1, k >> 4 & 1, k >> 5 & 1, k >> 6 & 1, s.co, s.marke < MARKEN ? MARKE[s.marke] : "", s.status[0],
                  s.status[1], s.status[2]);
}

inline int json_satz(const Satz &s, char *z, size_t g) {
  char a[12], b[12], c[12];
  zahl(a, sizeof(a), s.brennkorb, true, '.');
  zahl(b, sizeof(b), s.rauchrohr, true, '.');
  zahl(c, sizeof(c), s.strom, true, '.');
  return snprintf(z, g, "[%u,%s,%s,%s,%d,%d,%d]", (unsigned) s.zeit, s.brennkorb == KEIN_WERT ? "null" : a,
                  s.rauchrohr == KEIN_WERT ? "null" : b, c, s.bits, s.co, s.marke);
}

// Fasst mehrere Sekunden zu einem Punkt zusammen, ohne kurze Schaltvorgaenge, Stromspitzen oder Ereignisse zu verlieren
inline void sammeln(Satz &ziel, const Satz &s) {
  if (s.brennkorb != KEIN_WERT) ziel.brennkorb = s.brennkorb;
  if (s.rauchrohr != KEIN_WERT) ziel.rauchrohr = s.rauchrohr;
  ziel.strom = std::max(ziel.strom, s.strom);
  ziel.bits |= s.bits;
  ziel.co = std::max(ziel.co, s.co);
  if (s.marke) ziel.marke = s.marke;
}

static const char SEITE[] = R"HTML(<!DOCTYPE html><html lang="de"><head><meta charset="utf-8"><title>Ölofen Messwerte</title>
<meta name="viewport" content="width=device-width,initial-scale=1"><style>
:root{color-scheme:light dark;--t:light-dark(#15181d,#eceff4);--g:light-dark(#e2e6ec,#2b333f);--b:light-dark(#fff,#12161d)}*{box-sizing:border-box}
body{margin:0;font:17px/1.45 system-ui,sans-serif;background:var(--b);color:var(--t)}
header{background:#b91c1c;color:#fff;padding:12px 16px}h1{font-size:22px;margin:0}header p{margin:2px 0 0}h2{font-size:18px;margin:22px 0 8px}
main{max-width:1000px;margin:auto;padding:16px}
.w{display:grid;grid-template-columns:repeat(auto-fit,minmax(145px,1fr));gap:16px}.w b{display:block;font-size:28px;line-height:1.2}
.r{display:flex;gap:8px;margin:16px 0;flex-wrap:wrap}.r>*{flex:1;text-align:center;padding:8px 4px;border-radius:6px;background:var(--g);color:inherit;white-space:nowrap}
.r .e{background:#ff9600;color:#000;font-weight:600}button{font:16px system-ui;border:0;min-height:44px;cursor:pointer}button[aria-pressed=true]{background:#1d4ed8;color:#fff}
canvas{width:100%;display:block;touch-action:pan-y}#i{min-height:3.2em;margin:6px 0;font-size:15px}
a.k{display:inline-block;background:#1d4ed8;color:#fff;padding:11px 16px;border-radius:6px;text-decoration:none;margin:0 8px 8px 0}small{opacity:.8}
#co{display:none;background:#b91c1c;color:#fff;font-weight:700;padding:14px 16px;border-radius:6px;margin-bottom:16px}
</style></head><body><header><h1>Ölofen: Messwerte</h1><p>Tischaufbau ohne 230 V. Relais lassen sich nur am Display schalten.</p></header><main>
<div id="co">CO-ALARM: Fenster öffnen, Raum verlassen. Den Melder selbst prüfen.</div>
<div class="w"><div>Brennkorb<b id="a">–</b><small id="sa"></small></div><div>Rauchrohr<b id="b">–</b><small id="sb"></small></div><div>Strom<b id="c">–</b><small id="sc"></small></div><div>CO-Melder<b id="d">–</b><small id="sd"></small></div></div>
<div class="r" id="r"></div>
<h2>Verlauf</h2><div class="r" id="z"></div><canvas id="g"></canvas><p id="i">Ins Diagramm tippen zeigt die Werte zu diesem Zeitpunkt.</p>
<h2>Ereignis markieren</h2><div class="r" id="m"></div>
<h2>Herunterladen</h2><p><a class="k" href="/messung.csv?h=24" download>CSV, letzte 24 h</a><a class="k" id="al" href="/messung.csv?h=0" download hidden>CSV, alles</a></p>
<p><small id="f"></small></p><p><a href="/update">Firmware-Update</a></p></main><script>
const $=i=>document.getElementById(i),TS=['nicht angeschlossen','','Fühler offen','Kurzschluss gegen GND','Kurzschluss gegen 3,3 V'],
SS=['nicht angeschlossen','','Mitte falsch','übersteuert','ADC-Fehler'],CO=['aus','wartet','ok','kein Signal','gestört','ALARM'],
MK=['','Neustart','Zündung','Flamme an','Großbrand','Flamme aus','Notiz'],SP=[['K1 Zündung',1],['K2 Ölventil',2],['K3 Groß/Klein',4],['K4 Reserve',8],['Testsignal',16],['Taster S1',32],['Taster S2',64]],
n=(v,k)=>v.toFixed(k).replace('.',','),FA='#e4572e',FB='#159a8c',FC='#7b61d9';
let R=+(function(){try{return localStorage.R}catch(e){}}()||3600),h=[],dt=1,mf=.5,cur=null;
const uhr=(t,s)=>new Date(t*1000).toLocaleTimeString('de',{hour:'2-digit',minute:'2-digit',second:s?'2-digit':undefined});
[[600,'10 min'],[3600,'1 h'],[21600,'6 h'],[86400,'24 h']].forEach(([s,t])=>{const b=document.createElement('button');b.textContent=t;b.onclick=()=>{R=s;try{localStorage.R=s}catch(e){}cur=null;kn();lad()};b.v=s;$('z').append(b)});
const kn=()=>[...$('z').children].forEach(b=>b.setAttribute('aria-pressed',b.v===R));kn();
MK.slice(2).forEach((t,i)=>{const b=document.createElement('button');b.textContent=t;b.onclick=async()=>{let ok=0;try{ok=(await fetch('/marke?c='+(i+2),{method:'POST',headers:{'X-Oelofen':'marke'}})).ok}catch(e){}b.textContent=ok?t+' ✓':'Fehler';setTimeout(()=>{b.textContent=t;lad()},1500)};$('m').append(b)});
let geo=null;
function mal(){const c=$('g'),w=c.clientWidth,L=104,Rr=12,HT=200,HS=110,Z=24,oben=88,H=oben+HT+28+HS+18+Z*(SP.length+1)+28,d=devicePixelRatio||1;c.style.height=H+'px';c.width=w*d;c.height=H*d;
const x=c.getContext('2d'),tx=getComputedStyle(document.body).color;x.scale(d,d);x.font='13px system-ui';x.fillStyle=tx;if(!h.length){x.fillText('Noch keine Messwerte',10,24);return}
const t1=h[h.length-1][0],t0=t1-R,X=t=>L+(w-L-Rr)*(t-t0)/R,luecke=dt*3+3;geo={L,b:w-L-Rr,t0};
const linie=(x1,y1,x2,y2,a)=>{x.globalAlpha=a;x.strokeStyle=tx;x.lineWidth=1;x.beginPath();x.moveTo(x1,y1);x.lineTo(x2,y2);x.stroke();x.globalAlpha=1};
const feld=(y0,ho,reihen,ein,mind)=>{const v=h.flatMap(p=>reihen.map(r=>r[0](p))).filter(y=>y!==null);let lo=mind?0:Math.min(...v),hi=Math.max(...v,mind||-1e9);if(!v.length){lo=0;hi=mind||100}
const sw=[5,10,20,25,50,100,200,250,500,1000].find(q=>(hi-lo)/q<=4)||2000;lo=Math.floor(lo/sw)*sw;hi=Math.max(Math.ceil(hi/sw+.05)*sw,lo+sw);const Y=q=>y0+ho*(hi-q)/(hi-lo);
for(let q=lo;q<=hi;q+=sw){linie(L,Y(q),w-Rr,Y(q),q>lo?.18:.5);x.textAlign='right';x.fillStyle=tx;x.fillText(Math.round(q)+ein,L-8,Y(q)+4)}
reihen.forEach(([f,farbe])=>{x.strokeStyle=farbe;x.lineWidth=2;x.lineJoin='round';x.beginPath();let vor=null;h.forEach(p=>{const q=f(p);if(q===null){vor=null;return}vor!==null&&p[0]-vor<=luecke?x.lineTo(X(p[0]),Y(q)):(x.moveTo(X(p[0]),Y(q)),x.lineTo(X(p[0])+1,Y(q)));vor=p[0]});x.stroke()})};
let y=oben;x.textAlign='left';let lx=L;[['Brennkorb',FA],['Rauchrohr',FB]].forEach(([t,f])=>{x.fillStyle=f;x.fillRect(lx,y-78,16,5);x.fillStyle=tx;x.fillText(t,lx+21,y-71);lx+=x.measureText(t).width+38});
feld(y,HT,[[p=>p[1],FA],[p=>p[2],FB]],' °C',0);y+=HT+28;x.textAlign='left';x.fillStyle=FC;x.fillRect(L,y-16,16,5);x.fillStyle=tx;x.fillText('Trafostrom',L+21,y-9);feld(y,HS,[[p=>p[3]/mf,FC]],' mA',20);y+=HS+18;
const ys=y;[...SP.map(([t,b])=>[t,p=>p[4]&b?'#ff9600':null]),['CO-Melder',p=>[null,'#9aa3af',FB,'#ff9600','#ff9600','#d11a1a'][p[5]]]].forEach(([t,f],i)=>{const yy=y+i*Z;x.textAlign='right';x.fillStyle=tx;x.fillText(t,L-8,yy+16);linie(L,yy+Z-1,w-Rr,yy+Z-1,.18);
let a=null,fa=null;const zu=e=>{if(fa){x.fillStyle=fa;x.fillRect(X(a),yy+4,Math.max(X(e)-X(a),2),Z-9)}fa=null};h.forEach((p,j)=>{const q=f(p),v=j?h[j-1][0]:p[0];if(p[0]-v>luecke)zu(v+dt);if(q!==fa){zu(p[0]);a=p[0];fa=q}});zu(t1+dt)});y+=Z*(SP.length+1);
const st=[60,120,300,600,900,1800,3600,7200,10800,21600].find(s=>R/s<=(w-L)/62)||21600,off=new Date(t1*1000).getTimezoneOffset()*60;x.textAlign='center';x.fillStyle=tx;
for(let t=Math.ceil((t0-off)/st)*st+off;t<=t1;t+=st){linie(X(t),oben,X(t),y,.12);if(X(t)>L+14&&X(t)<w-24)x.fillText(uhr(t),X(t),y+18)}
let lm=[-1e9,-1e9,-1e9];h.forEach(p=>{if(!p[6])return;const X0=X(p[0]),t=MK[p[6]]||'?',b=x.measureText(t).width+8;x.setLineDash([4,3]);linie(X0,oben-2,X0,y,.7);x.setLineDash([]);const r=X0+b>w-Rr,l=r?X0-b:X0;const k=lm.findIndex(q=>q<=l);if(k<0){x.setLineDash([]);return}lm[k]=l+b;x.fillStyle=tx;x.globalAlpha=.85;x.fillRect(l,oben-60+k*19,b,17);x.globalAlpha=1;x.fillStyle=getComputedStyle(document.body).backgroundColor;x.textAlign='left';x.fillText(t,l+4,oben-47+k*19)});
if(cur!==null){const p=h.reduce((a,b)=>Math.abs(b[0]-cur)<Math.abs(a[0]-cur)?b:a);linie(X(p[0]),oben,X(p[0]),y,1);const an=SP.filter(s=>p[4]&s[1]).map(s=>s[0]);
$('i').textContent=uhr(p[0],1)+(p[4]&128?' (Uhrzeit geschätzt)':'')+' · Brennkorb '+(p[1]===null?'–':n(p[1],1)+' °C')+' · Rauchrohr '+(p[2]===null?'–':n(p[2],1)+' °C')+' · '+Math.round(p[3]/mf)+' mA · ein: '+(an.join(', ')||'nichts')+' · CO: '+CO[p[5]]+(p[6]?' · '+MK[p[6]]:'')}}
$('g').addEventListener('pointerdown',zeig);$('g').addEventListener('pointermove',e=>{if(e.pointerType==='mouse'||e.pressure>0)zeig(e)});
function zeig(e){if(!geo)return;const q=(e.offsetX-geo.L)/geo.b;if(q<0||q>1)return;cur=geo.t0+q*R;mal()}
async function lad(){const s=R;try{const j=await(await fetch('/verlauf.json?s='+s,{cache:'no-store'})).json();if(s!==R)return;h=j.w;dt=j.d;mal()}catch(e){}}
async function neu(){try{const j=await(await fetch('/daten.json',{cache:'no-store'})).json(),p=j.w;if(!p){$('f').textContent='Noch keine Messwerte';return}mf=j.f;
$('a').textContent=p[1]===null?'–':n(p[1],1)+' °C';$('b').textContent=p[2]===null?'–':n(p[2],1)+' °C';$('sa').textContent=TS[j.s[0]];$('sb').textContent=TS[j.s[1]];
const so=j.s[2]===1||j.s[2]===3;$('c').textContent=so?Math.round(p[3]/j.f)+' mA':'–';$('sc').textContent=SS[j.s[2]]||n(p[3],1)+' mV'+(p[4]&16?', Testsignal':'');
$('d').textContent=CO[p[5]];$('sd').textContent=p[5]===0?'am Display einschalten':p[5]===1?'auf Lebenszeichen':p[5]===3?'seit über 3 min':'';$('co').style.display=p[5]===5?'block':'none';
$('r').innerHTML=[0,1,2,3].map(i=>'<span class="'+(p[4]>>i&1?'e':'')+'">K'+(i+1)+' '+(p[4]>>i&1?'EIN':'aus')+'</span>').join('');$('al').hidden=!j.p;
const s=j.l;$('f').textContent=j.v+' · läuft seit '+Math.floor(s/3600)+' h '+Math.floor(s/60)%60+' min · Start: '+j.n+' · '+(j.p?'Aufzeichnung bleibt nach einem Neustart erhalten, Platz für ca. '+j.d+' Tage':'Aufzeichnung ist nach einem Neustart weg, vorher herunterladen')+(j.z?'':' · Uhrzeit noch unbekannt')}
catch(e){$('f').textContent='Keine Verbindung zum ESP32'}}
neu();lad();setInterval(neu,2000);let k=0;setInterval(()=>{if(!document.hidden&&(R<=3600||++k%6===0))lad()},5000);addEventListener('resize',mal);
</script></body></html>)HTML";

}  // namespace mess

#ifdef ESP_PLATFORM
#include <atomic>
#include <cstdlib>
#include <string>
#include "co_melder.h"
#include "esp_heap_caps.h"
#include "esp_http_server.h"
#include "esp_partition.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "strom_messen.h"
#include "update_wlan.h"
#include "wlan_einrichten.h"

namespace mess {

struct Partition {
  const esp_partition_t *p = nullptr;
  uint32_t groesse() { return p == nullptr ? 0 : p->size; }
  bool lesen(uint32_t a, void *z, uint32_t n) { return esp_partition_read(p, a, z, n) == ESP_OK; }
  bool schreiben(uint32_t a, const void *q, uint32_t n) { return esp_partition_write(p, a, q, n) == ESP_OK; }
  bool loeschen(uint32_t a, uint32_t n) { return esp_partition_erase_range(p, a, n) == ESP_OK; }
};

static Satz *ring = nullptr;
static uint32_t platz = 0, gesamt = 0;  // gesamt = Saetze im Ring, je geschrieben
static uint32_t gesichert = 0;          // bis hierher im Flash
static uint32_t start_nr = 0, basis = 1;
static bool uhr_ok = false;
static Protokoll<Partition> flash;
static SemaphoreHandle_t schloss = nullptr, flash_schloss = nullptr;
static httpd_handle_t server = nullptr;
static const char *version = "";
static char neustart[40] = "";
static std::atomic<int> marke{1};  // erster Satz = Neustart
static verlauf::Liste ereignisse;
static verlauf::Kurve kurve;

inline uint32_t laufzeit() { return (uint32_t) (esp_timer_get_time() / 1000000); }

inline void vorbereiten(const char *v) {
  version = v;
  schloss = xSemaphoreCreateMutex();
  flash_schloss = xSemaphoreCreateMutex();
  platz = 24 * 3600;
  ring = static_cast<Satz *>(heap_caps_malloc(platz * sizeof(Satz), MALLOC_CAP_SPIRAM));
  if (ring == nullptr) {  // ohne PSRAM: 10 Minuten
    platz = 600;
    ring = static_cast<Satz *>(malloc(platz * sizeof(Satz)));
    if (ring == nullptr) platz = 0;
  }
  // Partition gibt es erst nach einmaligem Aufspielen der .factory.bin ueber USB, sonst nur PSRAM
  flash.f.p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "messung");
  auto *s = static_cast<Satz *>(malloc(Protokoll<Partition>::JE * sizeof(Satz)));
  if (s != nullptr && platz > 0 && flash.oeffnen()) {  // die letzten 24 h zurueckholen
    const uint32_t bis = flash.letzter(), n = platz / Protokoll<Partition>::JE;
    for (uint32_t q = std::max(flash.erster(), bis > n ? bis - n + 1 : 1); q <= bis; q++) {
      const int k = flash.sektor(q, s);
      for (int i = 0; i < k; i++) ring[gesamt++ % platz] = s[i];
    }
    if (gesamt > 0) basis = ring[(gesamt - 1) % platz].zeit + 1;
  }
  free(s);
  start_nr = gesichert = gesamt;
  for (uint32_t i = gesamt > platz ? gesamt - platz : 0, ab = i; i < gesamt; i++)
    verlauf::vergleichen(i > ab ? &ring[(i - 1) % platz] : nullptr, ring[i % platz], i, [](const verlauf::Ereignis &e) { ereignisse.dazu(e); });
}

// Einmal pro Sekunde aus der Hauptschleife. Die Uhrzeit wird nachgetragen, sobald sie bekannt ist.
inline void schreiben(Satz s) {
  if (platz == 0) return;
  const uint32_t lz = laufzeit();
  const time_t t = ::time(nullptr);
  xSemaphoreTake(schloss, portMAX_DELAY);
  if (!uhr_ok && t > 1700000000) {
    const uint32_t neu = (uint32_t) t - lz;
    for (uint32_t i = std::max(start_nr, gesamt > platz ? gesamt - platz : 0); i < gesamt; i++) {
      Satz &r = ring[i % platz];
      r.zeit = r.zeit - basis + neu;
      r.bits &= ~GESCHAETZT;
    }
    basis = neu;
    uhr_ok = true;
  }
  s.zeit = basis + lz;
  if (!uhr_ok) s.bits |= GESCHAETZT;
  s.marke = marke.exchange(0);
  verlauf::vergleichen(gesamt ? &ring[(gesamt - 1) % platz] : nullptr, s, gesamt, [](const verlauf::Ereignis &e) { ereignisse.dazu(e); });
  ring[gesamt % platz] = s;
  gesamt++;
  const uint32_t offen = gesamt - gesichert;
  xSemaphoreGive(schloss);
  if (!flash.da() || offen < 60 || (!uhr_ok && lz < 600)) return;
  // Nur diese Task schreibt in den Ring, daher ist das Lesen hier ohne Schloss sicher
  xSemaphoreTake(flash_schloss, portMAX_DELAY);
  static Satz puffer[60];
  while (gesichert < gesamt) {
    uint32_t n = 0;
    while (n < 60 && gesichert + n < gesamt) { puffer[n] = ring[(gesichert + n) % platz]; n++; }
    if (!flash.anhaengen(puffer, n)) break;
    gesichert += n;
  }
  xSemaphoreGive(flash_schloss);
}

// Die drei folgenden nur aus der Hauptschleife aufrufen, sie ist die einzige, die in den Ring schreibt
inline void kurve_neu(uint32_t dauer) {
  if (gesamt == 0) { kurve.leeren(0, dauer); return; }
  kurve.leeren(ring[(gesamt - 1) % platz].zeit, dauer);
  const uint32_t n = std::min(std::min(gesamt, platz), dauer);
  for (uint32_t i = gesamt - n; i < gesamt; i++) kurve.dazu(ring[i % platz]);
}
inline int ereignis_anzahl() {  // ohne die, deren Satz schon ueberschrieben ist
  int n = (int) ereignisse.anzahl();
  while (n > 0 && gesamt > platz && ereignisse.neuestes(n - 1).nr < gesamt - platz) n--;
  return n;
}
inline const Satz &satz_von(const verlauf::Ereignis &e) { return ring[e.nr % platz]; }

// Kopiert bis zu n Saetze ab laufender Nummer nr. nr wird vorgezogen, falls die alten schon ueberschrieben sind.
inline int holen(uint32_t &nr, Satz *ziel, int n) {
  int k = 0;
  xSemaphoreTake(schloss, portMAX_DELAY);
  if (platz && gesamt > platz && nr < gesamt - platz) nr = gesamt - platz;
  while (k < n && nr < gesamt) ziel[k++] = ring[nr++ % platz];
  xSemaphoreGive(schloss);
  return k;
}

inline int parameter(httpd_req_t *r, const char *name, int sonst) {
  char q[48], w[12];
  if (httpd_req_get_url_query_str(r, q, sizeof(q)) != ESP_OK || httpd_query_key_value(q, name, w, sizeof(w)) != ESP_OK) return sonst;
  return atoi(w);
}

inline esp_err_t seite(httpd_req_t *r) {
  if (einr::erlaubt(r)) return einr::umleiten(r);  // Handy im Einrichtungs-WLAN
  httpd_resp_set_type(r, "text/html; charset=utf-8");
  return httpd_resp_send(r, SEITE, HTTPD_RESP_USE_STRLEN);
}

inline esp_err_t daten(httpd_req_t *r) {
  char z[400], w[96] = "null";
  Satz s = {};
  uint32_t nr = gesamt ? gesamt - 1 : 0;
  if (holen(nr, &s, 1)) json_satz(s, w, sizeof(w));
  snprintf(z, sizeof(z),
           "{\"w\":%s,\"s\":[%d,%d,%d],\"f\":%.2f,\"v\":\"%s\",\"n\":\"%s\",\"l\":%u,\"a\":%u,\"z\":%d,\"p\":%d,\"d\":%u}", w,
           s.status[0], s.status[1], s.status[2], strom::MV_JE_MA, version, neustart, (unsigned) laufzeit(),
           (unsigned) std::min(gesamt, platz), uhr_ok, flash.da(), (unsigned) (flash.platz() / 86400));
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_send(r, z, HTTPD_RESP_USE_STRLEN);
}

// Letzte s Sekunden, hoechstens rund 600 Punkte
inline esp_err_t verlauf(httpd_req_t *r) {
  const uint32_t dauer = std::min(std::max(parameter(r, "s", 3600), 60), 86400), schritt = std::max(dauer / 600, (uint32_t) 1);
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  std::string aus = "{\"d\":" + std::to_string(schritt) + ",\"w\":[";
  char z[96];
  Satz s[16], punkt = {};
  uint32_t ende = gesamt, nr = ende > dauer ? ende - dauer : 0, ab = 0;
  if (ende > 0) {
    uint32_t l = ende - 1;
    if (holen(l, s, 1) && s[0].zeit > dauer) ab = s[0].zeit - dauer;
  }
  bool erster = true, voll = false;
  auto raus = [&]() {
    if (!voll) return;
    json_satz(punkt, z, sizeof(z));
    if (!erster) aus += ',';
    erster = false;
    aus += z;
    voll = false;
  };
  int n;
  while (nr < ende && (n = holen(nr, s, 16)) > 0) {
    for (int i = 0; i < n; i++) {
      if (s[i].zeit < ab) continue;
      if (voll && s[i].zeit / schritt != punkt.zeit / schritt) raus();
      if (!voll) { punkt = s[i]; voll = true; } else sammeln(punkt, s[i]);
    }
    if (aus.size() > 1000) {
      if (httpd_resp_send_chunk(r, aus.data(), aus.size()) != ESP_OK) return ESP_FAIL;
      aus.clear();
    }
  }
  raus();
  aus += "]}";
  if (httpd_resp_send_chunk(r, aus.data(), aus.size()) != ESP_OK) return ESP_FAIL;
  return httpd_resp_send_chunk(r, nullptr, 0);
}

inline esp_err_t csv(httpd_req_t *r) {
  const int h = parameter(r, "h", 24);
  httpd_resp_set_type(r, "text/csv; charset=utf-8");
  httpd_resp_set_hdr(r, "Content-Disposition", "attachment; filename=\"oelofen-messung.csv\"");
  std::string aus = CSV_KOPF;
  aus.reserve(3000);
  char z[176];
  auto senden = [&](const Satz *s, int n) {
    for (int i = 0; i < n; i++) {
      csv_zeile(s[i], z, sizeof(z));
      aus += z;
      if (aus.size() > 1500) {
        if (httpd_resp_send_chunk(r, aus.data(), aus.size()) != ESP_OK) return false;
        aus.clear();
      }
    }
    return true;
  };
  uint32_t nr = 0;
  const uint32_t ende = gesamt;
  if (h > 0 && ende > (uint32_t) h * 3600) nr = ende - h * 3600;
  if (h == 0 && flash.da()) {  // alles: zuerst Flash, dann der noch nicht gesicherte Rest
    auto *b = static_cast<Satz *>(malloc(Protokoll<Partition>::JE * sizeof(Satz)));
    if (b == nullptr) return ESP_FAIL;
    uint32_t grenze = 0;
    for (uint32_t q = flash.erster(); q <= flash.letzter(); q++) {
      xSemaphoreTake(flash_schloss, portMAX_DELAY);
      const int k = flash.sektor(q, b);
      grenze = gesichert;
      xSemaphoreGive(flash_schloss);
      if (!senden(b, k)) { free(b); return ESP_FAIL; }
    }
    free(b);
    nr = grenze;
  }
  Satz s[16];
  int n;
  while (nr < ende && (n = holen(nr, s, 16)) > 0)
    if (!senden(s, n)) return ESP_FAIL;
  if (!aus.empty() && httpd_resp_send_chunk(r, aus.data(), aus.size()) != ESP_OK) return ESP_FAIL;
  return httpd_resp_send_chunk(r, nullptr, 0);
}

// Setzt nur eine Markierung im Diagramm. Der eigene Header haelt fremde Webseiten ab.
inline esp_err_t markieren(httpd_req_t *r) {
  char k[8] = "";
  const int c = parameter(r, "c", 0);
  if (httpd_req_get_hdr_value_str(r, "X-Oelofen", k, sizeof(k)) != ESP_OK || strcmp(k, "marke") != 0 || c < 2 || c >= MARKEN) {
    upd::antwort(r, "403 Forbidden", "Nicht erlaubt.");
    return ESP_FAIL;
  }
  marke = c;
  return httpd_resp_send(r, "ok", HTTPD_RESP_USE_STRLEN);
}

// Erst aufrufen, wenn das Netzwerk laeuft. Der Server arbeitet auf Kern 0, die Steuerung auf Kern 1.
inline void server_starten() {
  if (server != nullptr) return;
  httpd_config_t c = HTTPD_DEFAULT_CONFIG();
  c.core_id = 0;
  c.task_priority = 1;
  c.stack_size = 8192;
  c.lru_purge_enable = true;
  c.max_uri_handlers = 14;
  c.max_open_sockets = 6;  // einer von 10 bleibt fuer das DNS der WLAN-Einrichtung
  if (httpd_start(&server, &c) != ESP_OK) { server = nullptr; return; }
  const httpd_uri_t u[] = {{"/", HTTP_GET, seite, nullptr}, {"/daten.json", HTTP_GET, daten, nullptr},
                           {"/verlauf.json", HTTP_GET, verlauf, nullptr}, {"/messung.csv", HTTP_GET, csv, nullptr},
                           {"/marke", HTTP_POST, markieren, nullptr}};
  for (const auto &x : u) httpd_register_uri_handler(server, &x);
  upd::version = version;
  upd::anmelden(server);
  einr::anmelden(server);
}

}  // namespace mess
#endif
