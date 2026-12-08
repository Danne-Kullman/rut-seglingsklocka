#pragma once
// ap_client.h - AP-kommandon over TCP (port 10111) till ap_server.py.
// Ersatter apCommands/apStatusText/apBestall/apNatverk i huvudfilen.
// Inkludera EFTER att dessa globaler deklarerats:
//   natSession, klockLage, avstangningBegard, apKo, apBusy, apStatus, loggHandelse()
#include <Arduino.h>
#include <WiFi.h>

// false = AP_DEBUG: servern loggar bara. true = servern far skicka till N2K
// (kraver dessutom att servern startats med --live).
#define AP_LIVE false
#define AP_PORT 10111

struct ApRequest { int command; uint32_t session; uint32_t created; };

static const char* const apCommands[] = {
#if AP_LIVE
  "AP COURSE +1\n", "AP COURSE -1\n", "AP TACK PORT\n", "AP TACK STARBOARD\n"
#else
  "AP_DEBUG COURSE +1\n", "AP_DEBUG COURSE -1\n",
  "AP_DEBUG TACK PORT\n", "AP_DEBUG TACK STARBOARD\n"
#endif
};
#if AP_LIVE
static const char* const apOkSvar = "OK SENT";
#else
static const char* const apOkSvar = "OK LOGGED";
#endif

// 0 Redo 1 Skickar 2 OK 3 WiFi 4 Anslutning 5 Okant 6 Avbrutet 7 Upptagen 8 Avvisad 9 mDNS
static const char* const apStatusText[] = {
  "Redo", "Skickar...", "Loggat", "WiFi av / saknas",
  "Anslutning misslyckades", "Svar saknas: okant resultat",
  "Avbrutet", "Upptagen", "Server avvisade", "mDNS saknas"
};
#if AP_LIVE
#undef apStatusText
static const char* const apStatusText[] = {
  "Redo", "Skickar...", "Skickat", "WiFi av / saknas",
  "Anslutning misslyckades", "Svar saknas: okant resultat",
  "Avbrutet", "Upptagen", "Server avvisade", "mDNS saknas"
};
#endif

// UI-tradden: lagger bara en forfragan i kon.
inline void apBestall(int command) {
  if (command < 0 || command > 3) return;
  if (apBusy.load()) return;
  if (klockLage.load() || avstangningBegard.load() || WiFi.status() != WL_CONNECTED) {
    apStatus.store(3);
    return;
  }
  if (!apKo) { apStatus.store(6); return; }
  apBusy.store(true);
  apStatus.store(1);
  ApRequest request{command, natSession.load(), millis()};
  if (xQueueSend(apKo, &request, 0) != pdTRUE) {
    apStatus.store(7);
    apBusy.store(false);
  }
}

// Anropas bara fran natverkstradden. Ett kommando = en anslutning, aldrig omsandning.
inline void apNatverk(IPAddress ip) {
  ApRequest request;
  if (!apKo || xQueueReceive(apKo, &request, 0) != pdTRUE) return;
  int result = 6;
  WiFiClient client;
  auto giltig = [&]() {
    return !klockLage.load() && !avstangningBegard.load() &&
           request.session == natSession.load() &&
           millis() - request.created < 1200 && WiFi.status() == WL_CONNECTED;
  };
  if (!giltig()) result = (WiFi.status() != WL_CONNECTED) ? 3 : 6;
  else if (ip == IPAddress(0, 0, 0, 0)) result = 9;
  else {
    result = 4;
    if (client.connect(ip, AP_PORT, 400)) {
      result = 6;
      if (giltig()) {                       // kolla igen efter connect
        client.setTimeout(1);
        const char* cmd = apCommands[request.command];
        result = 5;                         // efter skrivstart: utan svar = okant
        if (client.write((const uint8_t*)cmd, strlen(cmd)) == strlen(cmd)) {
          char reply[64] = {};
          size_t len = 0;
          uint32_t started = millis();
          while (millis() - started < 600 && !klockLage.load() &&
                 !avstangningBegard.load() && request.session == natSession.load()) {
            if (client.available()) {
              int ch = client.read();
              if (ch == '\n') {
                reply[len] = 0;
                result = strcmp(reply, apOkSvar) == 0 ? 2 : 8;
                break;
              }
              if (ch >= 0 && ch != '\r') {
                if (len >= sizeof(reply) - 1) { result = 8; break; }
                reply[len++] = (char)ch;
              }
            } else {
              if (!client.connected()) break;
              vTaskDelay(pdMS_TO_TICKS(5));
            }
          }
        }
      }
    }
  }
  client.stop();
  loggHandelse("AP %d: %s", request.command, apStatusText[result]);
  apStatus.store(result);
  apBusy.store(false);
}
