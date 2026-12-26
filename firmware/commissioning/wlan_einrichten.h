// WLAN ueber das Handy einrichten, fuer oelofen-inbetriebnahme.yaml ab V1.1.
// Wird nur am Display geoeffnet (5 min). Der ESP32 macht dann ein eigenes WLAN auf, jedes Mal mit neuem Zufallspasswort.
// Solange es offen ist, ist die Verbindung zum Heimnetz getrennt. Relais lassen sich darueber nicht schalten.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace einr {

enum Zustand { ZU, SUCHE, OFFEN, VERBINDET, FERTIG, FEHLER };  // Reihenfolge wie in menue::einrichten
static const char *const NAME = "Oelofen";

// Wert eines Formularfelds aus "ssid=...&pw=...", false = fehlt, ungueltig oder zu lang
inline bool feld(const char *daten, const char *name, char *ziel, size_t g) {
  const size_t nl = strlen(name);
  const char *p = daten;
  while (p != nullptr && !(strncmp(p, name, nl) == 0 && p[nl] == '=')) {
    p = strchr(p, '&');
    if (p != nullptr) p++;
  }
  if (p == nullptr) return false;
  auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; };
  size_t n = 0;
  for (p += nl + 1; *p && *p != '&'; p++) {
    char c = *p;
    if (c == '+') c = ' ';
    else if (c == '%') {
      const int a = hex(p[1]), b = a < 0 ? -1 : hex(p[2]);
      if (b < 0 || (a == 0 && b == 0)) return false;
      c = (char) (a << 4 | b);
      p += 2;
    }
    if (n + 1 >= g) return false;
    ziel[n++] = c;
  }
  ziel[n] = 0;
  return true;
}

// Text fuer JSON, damit fremde WLAN-Namen nichts kaputt machen
inline void json_text(const char *t, std::string &aus) {
  char z[8];
  aus += '"';
  for (; *t; t++) {
    const auto c = (unsigned char) *t;
    if (c == '"' || c == '\\' || c < 32) { snprintf(z, sizeof(z), "\\u%04x", c); aus += z; }
    else aus += (char) c;
  }
  aus += '"';
}

// Antwortet auf jede A-Anfrage mit 192.168.4.1, damit das Handy die Seite von selbst oeffnet. Liefert die Laenge, 0 = verwerfen
inline int dns_antwort(uint8_t *d, int n, int platz) {
  if (n < 17 || (d[2] & 0x80) || d[4] != 0 || d[5] != 1) return 0;
  int p = 12;
  while (p < n && d[p] != 0) {
    if (d[p] > 63) return 0;
    p += d[p] + 1;
  }
  if (p + 5 > n) return 0;
  const bool a = d[p + 1] == 0 && d[p + 2] == 1;
  p += 5;
  d[2] = 0x84 | (d[2] & 1);
  d[3] = 0;
  d[6] = 0;
  d[7] = a;
  d[8] = d[9] = d[10] = d[11] = 0;
  if (!a) return p;
  if (p + 16 > platz) return 0;
  const uint8_t r[16] = {0xC0, 12, 0, 1, 0, 1, 0, 0, 0, 5, 0, 4, 192, 168, 4, 1};
  memcpy(d + p, r, 16);
  return p + 16;
}

static const char SEITE[] = R"HTML(<!DOCTYPE html><html lang="de"><head><meta charset="utf-8"><title>Ölofen WLAN</title>
<meta name="viewport" content="width=device-width,initial-scale=1"><style>
:root{color-scheme:light dark}*{box-sizing:border-box}
body{margin:0;font:17px/1.45 system-ui,sans-serif;background:light-dark(#fff,#12161d);color:light-dark(#15181d,#eceff4)}
header{background:#1d4ed8;color:#fff;padding:12px 16px}h1{font-size:22px;margin:0}main{max-width:560px;margin:auto;padding:16px}
label{display:block;margin:16px 0 4px;font-weight:600}input,select{font-size:17px;width:100%;padding:12px;border:1px solid #8a93a0;border-radius:6px;background:transparent;color:inherit}
option{color:#15181d;background:#fff}button{font:600 17px system-ui;background:#1d4ed8;color:#fff;border:0;border-radius:6px;padding:14px;width:100%;margin-top:20px}
button:disabled{opacity:.4}#m{font-weight:600;min-height:3em}.k{display:flex;gap:10px;align-items:center;font-weight:400}.k input{width:22px;height:22px}
</style></head><body><header><h1>Ölofen: WLAN einrichten</h1></header><main>
<label for="s">WLAN auswählen (nur 2,4 GHz)</label><select id="s"><option value="">Wird geladen …</option></select>
<div id="x" hidden><label for="n">Name des WLANs</label><input id="n" maxlength="32" autocapitalize="off" autocorrect="off"></div>
<label for="p">Passwort</label><input id="p" type="password" maxlength="63" autocapitalize="off" autocorrect="off">
<label class="k"><input type="checkbox" id="z">Passwort anzeigen</label><button id="b">Verbinden</button><p id="m"></p>
</main><script>
const $=i=>document.getElementById(i);const w=()=>{$('x').hidden=$('s').value!=='*'};$('s').onchange=w;$('z').onchange=()=>$('p').type=$('z').checked?'text':'password';
fetch('/netze.json').then(r=>r.json()).then(j=>{$('s').innerHTML='';j.forEach(t=>$('s').add(new Option(t,t)));$('s').add(new Option('Anderes WLAN …','*'));w()}).catch(()=>{$('s').innerHTML='';$('s').add(new Option('Anderes WLAN …','*'));w()});
$('b').onclick=async()=>{const s=$('s').value==='*'?$('n').value:$('s').value,p=$('p').value;if(!s){$('m').textContent='Bitte ein WLAN auswählen.';return}
if(p&&p.length<8){$('m').textContent='Das Passwort hat mindestens 8 Zeichen.';return}$('b').disabled=true;
try{const r=await fetch('/wlan',{method:'POST',headers:{'X-Oelofen':'wlan','Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({ssid:s,pw:p})});$('m').textContent=await r.text();if(!r.ok)$('b').disabled=false}
catch(e){$('m').textContent='Nicht erreicht. Ist das Handy noch im WLAN Oelofen?';$('b').disabled=false}};
</script></body></html>)HTML";

}  // namespace einr

#ifdef ESP_PLATFORM
#include <atomic>
#include "esp_http_server.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esphome/components/wifi/wifi_component.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "qrcodegen.h"

namespace einr {

static std::atomic<int> zustand{ZU};
static std::atomic<uint32_t> frei_bis{0};
static std::atomic<bool> neu{false};  // neue Zugangsdaten liegen bereit
static char passwort[11] = "", netz[33] = "", geheim[64] = "";
static std::string netze = "[]";  // nur aendern, solange zustand != OFFEN
static uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(3)];
static esp_netif_t *ap = nullptr;
static uint32_t seit = 0;

inline uint32_t jetzt() { return (uint32_t) (esp_timer_get_time() / 1000); }
inline int rest_s() {
  const int32_t r = (int32_t) (frei_bis - jetzt());
  return r > 0 ? r / 1000 : 0;
}

inline void dns_task(void *) {
  static uint8_t d[320];
  const int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (s >= 0) {
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(53);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    timeval t = {0, 500000};
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof(t));
    if (bind(s, reinterpret_cast<sockaddr *>(&a), sizeof(a)) == 0) {
      while (zustand == OFFEN) {
        sockaddr_in von = {};
        socklen_t l = sizeof(von);
        int n = recvfrom(s, d, 300, 0, reinterpret_cast<sockaddr *>(&von), &l);
        if (n > 0 && (n = dns_antwort(d, n, sizeof(d))) > 0) sendto(s, d, n, 0, reinterpret_cast<sockaddr *>(&von), l);
      }
    }
    close(s);
  }
  vTaskDelete(nullptr);
}

// Zurueck zum Heimnetz mit den gespeicherten (oder neuen) Zugangsdaten
inline void heimnetz() {
  esp_wifi_stop();
  esphome::wifi::global_wifi_component->enable();
}

inline void anfragen() {  // Suche startet erst im naechsten Durchlauf, damit das Bild vorher steht
  if (zustand != ZU && zustand != FEHLER) return;
  seit = jetzt();
  zustand = SUCHE;
}

inline void schliessen() {
  const int z = zustand;
  if (z == ZU) return;
  zustand = ZU;
  neu = false;
  if (z == OFFEN) heimnetz();
}

inline bool oeffnen() {
  auto *w = esphome::wifi::global_wifi_component;
  w->disable();
  if (ap == nullptr) ap = esp_netif_create_default_wifi_ap();
  if (ap == nullptr) return false;
  // Suche blockiert rund 1,5 s, alle Relais sind dabei aus
  std::string liste = "[";
  if (esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK && esp_wifi_start() == ESP_OK) {
    wifi_scan_config_t c = {};
    c.scan_time.active.min = 60;
    c.scan_time.active.max = 100;
    if (esp_wifi_scan_start(&c, true) == ESP_OK) {
      uint16_t n = 20;
      auto *r = new wifi_ap_record_t[n];
      if (esp_wifi_scan_get_ap_records(&n, r) == ESP_OK) {
        for (int i = 0; i < n; i++) {
          const char *t = reinterpret_cast<const char *>(r[i].ssid);
          bool doppelt = *t == 0;
          for (int j = 0; j < i; j++) doppelt |= strcmp(t, reinterpret_cast<const char *>(r[j].ssid)) == 0;
          if (doppelt) continue;
          if (liste.size() > 1) liste += ',';
          json_text(t, liste);
        }
      }
      delete[] r;
    }
    esp_wifi_stop();
  }
  netze = liste + "]";
  static const char ABC[] = "abcdefghjkmnpqrstuvwxyz23456789";  // ohne i, l, o, 0, 1
  for (int i = 0; i < 10; i++) {
    uint32_t z;
    do z = esp_random() & 31; while (z >= sizeof(ABC) - 1);
    passwort[i] = ABC[z];
  }
  passwort[10] = 0;
  wifi_config_t k = {};
  strcpy(reinterpret_cast<char *>(k.ap.ssid), NAME);
  strcpy(reinterpret_cast<char *>(k.ap.password), passwort);
  k.ap.ssid_len = strlen(NAME);
  k.ap.channel = 6;
  k.ap.max_connection = 2;
  k.ap.beacon_interval = 100;
  k.ap.authmode = WIFI_AUTH_WPA2_PSK;
  k.ap.pmf_cfg.capable = true;
  if (esp_wifi_set_mode(WIFI_MODE_AP) != ESP_OK || esp_wifi_set_config(WIFI_IF_AP, &k) != ESP_OK || esp_wifi_start() != ESP_OK) return false;
  char t[64];
  static uint8_t tmp[sizeof(qr)];
  snprintf(t, sizeof(t), "WIFI:T:WPA;S:%s;P:%s;;", NAME, passwort);
  if (!qrcodegen_encodeText(t, tmp, qr, qrcodegen_Ecc_LOW, 1, 3, qrcodegen_Mask_AUTO, true)) return false;
  neu = false;
  frei_bis = jetzt() + 5 * 60 * 1000;
  zustand = OFFEN;
  xTaskCreatePinnedToCore(dns_task, "dns", 3072, nullptr, 1, nullptr, 0);
  return true;
}

// Aus der Hauptschleife, alle 250 ms. true = Webserver muss laufen
inline bool schleife() {
  auto *w = esphome::wifi::global_wifi_component;
  switch (zustand) {
    case SUCHE:
      if (jetzt() - seit < 600) break;
      netz[0] = 0;
      if (oeffnen()) return true;
      heimnetz();
      zustand = FEHLER;
      break;
    case OFFEN:
      if (neu && jetzt() - seit > 1500) {  // Antwort an das Handy ist raus
        zustand = VERBINDET;
        neu = false;
        w->save_wifi_sta(netz, geheim);
        memset(geheim, 0, sizeof(geheim));
        heimnetz();
        seit = jetzt();
      } else if (!neu && rest_s() == 0) {
        schliessen();
      }
      break;
    case VERBINDET:
      if (w->is_connected()) zustand = FERTIG;
      else if (jetzt() - seit > 60000) zustand = FEHLER;
      break;
    case FEHLER:  // kann spaeter doch noch klappen
      if (netz[0] && w->is_connected()) zustand = FERTIG;
      break;
    default: break;
  }
  return false;
}

// Nur Geraete im eigenen WLAN 192.168.4.x, und nur solange es offen ist
inline bool erlaubt(httpd_req_t *r) {
  if (zustand != OFFEN || neu) return false;
  sockaddr_storage a = {};
  socklen_t l = sizeof(a);
  if (getpeername(httpd_req_to_sockfd(r), reinterpret_cast<sockaddr *>(&a), &l) != 0) return false;
  uint32_t ip = 0;
  if (a.ss_family == AF_INET) ip = reinterpret_cast<sockaddr_in *>(&a)->sin_addr.s_addr;
#if LWIP_IPV6
  else if (a.ss_family == AF_INET6) ip = reinterpret_cast<sockaddr_in6 *>(&a)->sin6_addr.un.u32_addr[3];
#endif
  return (ntohl(ip) & 0xFFFFFF00) == 0xC0A80400;
}

inline esp_err_t umleiten(httpd_req_t *r) {
  httpd_resp_set_status(r, "302 Found");
  httpd_resp_set_hdr(r, "Location", "http://192.168.4.1/wlan");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_send(r, "WLAN einrichten", HTTPD_RESP_USE_STRLEN);
}
inline esp_err_t unbekannt(httpd_req_t *r, httpd_err_code_t) {
  if (erlaubt(r)) return umleiten(r);
  httpd_resp_set_status(r, "404 Not Found");
  httpd_resp_send(r, "Seite nicht gefunden", HTTPD_RESP_USE_STRLEN);
  return ESP_FAIL;
}
inline esp_err_t gesperrt(httpd_req_t *r) {
  httpd_resp_set_status(r, "403 Forbidden");
  httpd_resp_set_type(r, "text/plain; charset=utf-8");
  httpd_resp_send(r, "Nur im WLAN „Oelofen“ möglich, solange die Einrichtung am Display offen ist.", HTTPD_RESP_USE_STRLEN);
  return ESP_FAIL;
}
inline esp_err_t seite(httpd_req_t *r) {
  if (!erlaubt(r)) return gesperrt(r);
  httpd_resp_set_type(r, "text/html; charset=utf-8");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_send(r, SEITE, HTTPD_RESP_USE_STRLEN);
}
inline esp_err_t liste(httpd_req_t *r) {
  if (!erlaubt(r)) return gesperrt(r);
  httpd_resp_set_type(r, "application/json");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  return httpd_resp_send(r, netze.data(), netze.size());
}
inline esp_err_t speichern(httpd_req_t *r) {
  char k[8] = "", d[320];
  if (!erlaubt(r) || httpd_req_get_hdr_value_str(r, "X-Oelofen", k, sizeof(k)) != ESP_OK || strcmp(k, "wlan") != 0) return gesperrt(r);
  size_t n = 0;
  bool gut = r->content_len < sizeof(d);
  while (gut && n < r->content_len) {
    const int m = httpd_req_recv(r, d + n, r->content_len - n);
    if (m <= 0) gut = false; else n += m;
  }
  d[gut ? n : 0] = 0;
  char s[33], p[64];
  httpd_resp_set_type(r, "text/plain; charset=utf-8");
  gut = gut && feld(d, "ssid", s, sizeof(s)) && feld(d, "pw", p, sizeof(p)) && s[0] != 0 && (p[0] == 0 || strlen(p) >= 8);
  memset(d, 0, sizeof(d));
  if (!gut) {
    httpd_resp_set_status(r, "400 Bad Request");
    httpd_resp_send(r, "Name oder Passwort ist ungültig.", HTTPD_RESP_USE_STRLEN);
    return ESP_FAIL;
  }
  strcpy(netz, s);
  strcpy(geheim, p);
  memset(p, 0, sizeof(p));
  seit = jetzt();
  neu = true;
  return httpd_resp_send(r, "Gespeichert. Der ESP32 verbindet sich jetzt, das Ergebnis steht am Display. Das WLAN „Oelofen“ geht dabei aus.",
                         HTTPD_RESP_USE_STRLEN);
}

inline void anmelden(httpd_handle_t server) {
  const httpd_uri_t u[] = {{"/wlan", HTTP_GET, seite, nullptr}, {"/netze.json", HTTP_GET, liste, nullptr}, {"/wlan", HTTP_POST, speichern, nullptr}};
  for (const auto &x : u) httpd_register_uri_handler(server, &x);
  httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, unbekannt);
}

}  // namespace einr
#endif
