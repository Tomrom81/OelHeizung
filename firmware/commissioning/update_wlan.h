// Firmware-Update ueber WLAN fuer oelofen-inbetriebnahme.yaml ab V0.9.
// Nur moeglich, solange das Update am Display freigegeben ist (5 min, alle Relais aus).
// Bewusst ohne Passwort: Es wuerde in den oeffentlich abgelegten Dateien stehen.
#pragma once
#include <atomic>
#include <cstdint>
#include <cstring>

namespace upd {

static const char *const PROJEKT = "oelofen-inbetriebnahme";
static const uint32_t FREIGABE_MS = 5 * 60 * 1000;
static const size_t KOPF = 32 + 256;  // Imagekopf + App-Beschreibung

enum Zustand { ZU, FRAGE, FREI, LAEUFT, FERTIG };

// nullptr = passt, sonst Grund. d zeigt auf mindestens KOPF Bytes.
inline const char *kopf_pruefen(const uint8_t *d) {
  uint32_t magie;
  memcpy(&magie, d + 32, 4);
  if (d[0] != 0xE9) return "Das ist keine Firmware-Datei.";
  if ((d[12] | d[13] << 8) != 9) return "Die Datei ist nicht für den ESP32-S3.";
  if (magie != 0xABCD5432) return "Falsche Datei: Für WLAN die .ota.bin nehmen, nicht die .factory.bin.";
  if (strncmp(reinterpret_cast<const char *>(d + 80), PROJEKT, 32) != 0) return "Die Datei gehört zu einem anderen Projekt.";
  return nullptr;
}

static const char SEITE[] = R"HTML(<!DOCTYPE html><html lang="de"><head><meta charset="utf-8"><title>Ölofen Update</title>
<meta name="viewport" content="width=device-width,initial-scale=1"><style>
:root{color-scheme:light dark}*{box-sizing:border-box}
body{margin:0;font:17px/1.45 system-ui,sans-serif;background:light-dark(#fff,#12161d);color:light-dark(#15181d,#eceff4)}
header{background:#b91c1c;color:#fff;padding:12px 16px}h1{font-size:22px;margin:0}main{max-width:700px;margin:auto;padding:16px}
input{font-size:16px;width:100%;margin:12px 0}button{font:600 17px system-ui;background:#1d4ed8;color:#fff;border:0;border-radius:6px;padding:13px 18px}
button:disabled{opacity:.4}progress{width:100%;height:18px;margin:14px 0}#m{font-weight:600;min-height:3em}a{color:light-dark(#1d4ed8,#8fb1ff)}
</style></head><body><header><h1>Ölofen: Update über WLAN</h1></header><main>
<ol><li>Am Display unten links auf die Zeile „WLAN“ tippen und das Update erlauben.</li><li>Die Datei mit der Endung <b>.ota.bin</b> auswählen.</li><li>Hochladen und danach 1 Minute nicht ausschalten.</li></ol>
<p id="z">Freigabe wird geprüft …</p><input type="file" id="d" accept=".bin"><button id="b" disabled>Hochladen</button><progress id="p" max="100" value="0" hidden></progress><p id="m"></p>
<p><a href="/">Zurück zu den Messwerten</a></p></main><script>
const $=i=>document.getElementById(i);let frei=0,an=0;
const kn=()=>$('b').disabled=an||!frei||!$('d').files.length;$('d').onchange=kn;
async function st(){if(an)return;try{const j=await(await fetch('/update.json',{cache:'no-store'})).json();if(an)return;frei=j.z===2;
$('z').textContent='Installiert: '+j.v+'. '+(frei?'Update ist erlaubt, noch '+Math.ceil(j.r/60)+' min.':'Update ist gesperrt. Bitte am Display erlauben.')+(j.p?' Neue Version wird noch geprüft, nicht ausschalten.':'')+(j.i?' Das letzte Update wurde zurückgenommen.':'')}
catch(e){frei=0;$('z').textContent='Keine Verbindung zum ESP32'}kn()}
async function pr(f){const a=new Uint8Array(await f.slice(0,288).arrayBuffer()),n=new TextDecoder().decode(a.slice(80,112)).split('\0')[0];
if(a.length<288||a[0]!==0xE9)return'Das ist keine Firmware-Datei.';if(a[32]!==0x32||a[33]!==0x54||a[34]!==0xCD||a[35]!==0xAB)return'Falsche Datei: Für WLAN die .ota.bin nehmen, nicht die .factory.bin.';
return n==='oelofen-inbetriebnahme'?'':'Die Datei gehört zu einem anderen Projekt.'}
$('b').onclick=async()=>{const w=await pr($('d').files[0]);if(w){$('m').textContent=w;return}an=1;kn();$('p').hidden=false;$('m').textContent='Wird übertragen …';const x=new XMLHttpRequest();x.open('POST','/update');
x.setRequestHeader('X-Oelofen','update');x.setRequestHeader('Content-Type','application/octet-stream');
x.upload.onprogress=e=>{$('p').value=100*e.loaded/e.total};
x.onload=()=>{const ok=x.status===200;$('m').textContent=x.responseText;if(ok)setTimeout(()=>{an=0;st()},15000);else{an=0;st()}};
x.onerror=()=>{$('m').textContent='Übertragung abgebrochen. Die alte Version läuft weiter.';an=0;st()};x.send($('d').files[0])};
st();setInterval(st,2000);
</script></body></html>)HTML";

}  // namespace upd

#ifdef ESP_PLATFORM
#include "esp_http_server.h"
#include "esp_ota_ops.h"
#include "esp_timer.h"

namespace upd {

static std::atomic<int> zustand{ZU};
static std::atomic<uint32_t> frei_bis{0};
static std::atomic<int> prozent{0};
static const char *version = "";

inline uint32_t jetzt_ms() { return (uint32_t) (esp_timer_get_time() / 1000); }
inline int rest_s() {
  const int32_t r = (int32_t) (frei_bis - jetzt_ms());
  return r > 0 ? r / 1000 : 0;
}
inline void freigeben() {
  frei_bis = jetzt_ms() + FREIGABE_MS;
  zustand = FREI;
}
// Bricht Frage oder Freigabe ab, eine laufende Uebertragung nicht.
inline void sperren() {
  int z = zustand;
  if (z == FRAGE || z == FREI) zustand.compare_exchange_strong(z, ZU);
}
// Neue Version laeuft auf Probe, bis sie nach 1 min bestaetigt wird. Bei Neustart vorher kommt die alte zurueck.
inline bool auf_probe() {
  esp_ota_img_states_t s;
  return esp_ota_get_state_partition(esp_ota_get_running_partition(), &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY;
}

inline void bestaetigen() {
  if (auf_probe()) esp_ota_mark_app_valid_cancel_rollback();
}

inline esp_err_t antwort(httpd_req_t *r, const char *status, const char *text) {
  httpd_resp_set_status(r, status);
  httpd_resp_set_type(r, "text/plain; charset=utf-8");
  httpd_resp_set_hdr(r, "Connection", "close");
  return httpd_resp_send(r, text, HTTPD_RESP_USE_STRLEN);
}

inline esp_err_t seite(httpd_req_t *r) {
  httpd_resp_set_type(r, "text/html; charset=utf-8");
  return httpd_resp_send(r, SEITE, HTTPD_RESP_USE_STRLEN);
}

inline esp_err_t info(httpd_req_t *r) {
  char z[120];
  snprintf(z, sizeof(z), "{\"z\":%d,\"r\":%d,\"v\":\"%s\",\"p\":%d,\"i\":%d}", (int) zustand, rest_s(), version, auf_probe(),
           esp_ota_get_last_invalid_partition() != nullptr);
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_send(r, z, HTTPD_RESP_USE_STRLEN);
}

// Liest genau n Bytes, wartet bei Funkloechern bis zu 20 s
inline bool empfangen(httpd_req_t *r, uint8_t *ziel, size_t n) {
  int pausen = 0;
  while (n > 0) {
    const int k = httpd_req_recv(r, reinterpret_cast<char *>(ziel), n);
    if (k == HTTPD_SOCK_ERR_TIMEOUT && ++pausen < 4) continue;
    if (k <= 0) return false;
    pausen = 0;
    ziel += k;
    n -= k;
  }
  return true;
}

inline const char *einspielen(httpd_req_t *r) {
  static uint8_t puffer[4096];
  const esp_partition_t *ziel = esp_ota_get_next_update_partition(nullptr);
  const size_t gesamt = r->content_len;
  if (ziel == nullptr) return "Kein Platz für ein Update.";
  if (gesamt < 100000 || gesamt > ziel->size) return "Die Dateigröße passt nicht.";
  size_t n = sizeof(puffer);
  if (!empfangen(r, puffer, n)) return "Übertragung abgebrochen. Die alte Version läuft weiter.";
  if (const char *grund = kopf_pruefen(puffer)) return grund;
  esp_ota_handle_t h = 0;
  if (esp_ota_begin(ziel, OTA_WITH_SEQUENTIAL_WRITES, &h) != ESP_OK) return "Speicher lässt sich nicht beschreiben.";
  size_t fertig = 0;
  while (true) {
    if (esp_ota_write(h, puffer, n) != ESP_OK) {
      esp_ota_abort(h);
      return "Fehler beim Schreiben. Die alte Version läuft weiter.";
    }
    fertig += n;
    prozent = (int) (100ULL * fertig / gesamt);
    if (fertig == gesamt) break;
    n = gesamt - fertig < sizeof(puffer) ? gesamt - fertig : sizeof(puffer);
    if (!empfangen(r, puffer, n)) {
      esp_ota_abort(h);
      return "Übertragung abgebrochen. Die alte Version läuft weiter.";
    }
  }
  if (esp_ota_end(h) != ESP_OK) return "Prüfsumme falsch. Die alte Version läuft weiter.";
  if (esp_ota_set_boot_partition(ziel) != ESP_OK) return "Umschalten fehlgeschlagen. Die alte Version läuft weiter.";
  return nullptr;
}

inline esp_err_t hochladen(httpd_req_t *r) {
  // Der eigene Header verhindert, dass eine fremde Webseite im Browser ein Update ausloest.
  char k[8] = "";
  if (httpd_req_get_hdr_value_str(r, "X-Oelofen", k, sizeof(k)) != ESP_OK || strcmp(k, "update") != 0) {
    antwort(r, "403 Forbidden", "Nicht erlaubt.");
    return ESP_FAIL;
  }
  int soll = FREI;
  if (rest_s() == 0 || !zustand.compare_exchange_strong(soll, LAEUFT)) {
    antwort(r, "403 Forbidden", "Update ist gesperrt. Bitte am Display erlauben.");
    return ESP_FAIL;
  }
  prozent = 0;
  const char *grund = einspielen(r);
  if (grund != nullptr) {
    freigeben();
    antwort(r, "400 Bad Request", grund);
    return ESP_FAIL;  // schliesst die Verbindung, Rest der Datei wird verworfen
  }
  antwort(r, "200 OK", "Fertig. Der ESP32 startet neu, bitte 1 Minute nicht ausschalten.");
  zustand = FERTIG;
  return ESP_OK;
}

inline void anmelden(httpd_handle_t server) {
  const httpd_uri_t u[] = {{"/update", HTTP_GET, seite, nullptr}, {"/update.json", HTTP_GET, info, nullptr},
                           {"/update", HTTP_POST, hochladen, nullptr}};
  for (const auto &x : u) httpd_register_uri_handler(server, &x);
}

}  // namespace upd
#endif
