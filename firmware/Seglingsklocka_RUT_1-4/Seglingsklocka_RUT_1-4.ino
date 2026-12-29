struct NmeaDecoded;
struct Instrumentdata;
struct ApRequest;

#include <Arduino.h>

struct NmeaDecoded {
  uint16_t validMask;
  uint16_t invalidMask;
  double values[12];
  bool harStw;
  double stw;
  bool harHdg;
  double hdg;
  double longitude;
  char utcDate[11];
  char utcTime[9];
};
#include <WiFi.h>
#if __has_include("wifi_config.h")
#include "wifi_config.h"
#else
#include "wifi_config.example.h"
#endif
#include <ESPmDNS.h>
#include <esp_system.h>
#include <esp_sleep.h>
#include <driver/rtc_io.h>
#include <Wire.h>
#include <memory>
#include <atomic>
#include <stdarg.h>
#include <time.h>
#include <sys/time.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>

#include "Arduino_GFX_Library.h"
#include "canvas/Arduino_Canvas.h"
#include "Arduino_DriveBus_Library.h"
// --- Inbyggd pin_config.h ---
#define XPOWERS_CHIP_AXP2101

#define LCD_SDIO0 4
#define LCD_SDIO1 5
#define LCD_SDIO2 6
#define LCD_SDIO3 7
#define LCD_SCLK 11
#define LCD_CS 12
#define LCD_RESET 8
#define LCD_WIDTH 410
#define LCD_HEIGHT 502

// TOUCH
#define IIC_SDA 15
#define IIC_SCL 14
#define TP_INT 38
#define TP_RESET 9

// SD
const int SDMMC_CLK = 2;
const int SDMMC_CMD = 1;
const int SDMMC_DATA = 3;
const int SDMMC_CS = 17;
// --- Slut pin_config.h ---
#include "HWCDC.h"
#include "ESP_I2S.h"
#include "es8311.h"


const int MDNS_FEL = -1001;

const uint32_t SKARMUPPDATERING_MS = 250;
const uint32_t LARMGRANS_MS = 5000;
const int LJUD_VOLYM = 100;
const int MUTE_KNAPP = 0;  // Sidoknappen BOOT
const int HOGTALARE_ENABLE = 46;
const uint32_t LJUD_SAMPLE_RATE = 16000;

const int ANTAL_INSTRUMENT = 12;
const int TWS_INDEX = 7, TWA_INDEX = 8, VMG_INDEX = 9;
const int STW_INDEX = 10, VATTENTEMP_INDEX = 11;
// Prototyp 2: Race, Cuise och Status/debug; klocklage med langt BOOT-tryck.
const int OVERSIKT_SIDA = 0;
const int STATUS_SIDA = 1;
const int FEL_SIDA = 2;
const int STROM_SIDA = 3;
const int DEBUG_SIDA = 4;
const int ANTAL_SIDOR = 5;
const char* sidNamn[] = {"OVERSIKT", "STATUS", "ANSLUTNING", "STROM", "DEBUG"};
const int VARIANT_RACE = 0, VARIANT_CUISE = 1, VARIANT_BATTERI = 2, VARIANT_AP = 3, VARIANT_APLAGE = 4, VARIANT_SERVICE = 5;
const int ANTAL_VARIANTER = 6;
const char* variantNamn[] = {"RACE", "CUISE", "BATTERI", "AP", "AP AV/PA", "STATUS/DEBUG"};
const int variantInstrument[2][6] = {
  {STW_INDEX, 1, 2, 3, TWA_INDEX, TWS_INDEX},
  {0, 1, TWS_INDEX, TWA_INDEX, 4, VATTENTEMP_INDEX}
};
int aktivVariant = VARIANT_RACE;
int variantForeFel = VARIANT_RACE;
const int GRID_VANSTER = 14, GRID_TOPP = 78;
const int GRID_BREDD = 382, GRID_RADHOJD = 126;
static_assert(sizeof(sidNamn) / sizeof(sidNamn[0]) == ANTAL_SIDOR, "Page count");
const uint32_t OMSTART_EFTER_MS = 60000;
const uint32_t AVSTANGNING_EFTER_MS = 300000;
// RTC-minne overlever ESP.restart(), men behandlas bara som giltigt efter
// var egen mjukvaruomstart. Ett nytt strompaslag startar en ny sekvens.
RTC_NOINIT_ATTR uint32_t omstartsMarkering;
const uint32_t OMSTART_MARKOR = 0x5345474C;

// Intern dataordning for NMEA-avkodning; detta ar inte separata skarmsidor.
const char* rubriker[] = {
  "SOG", "COG", "AWA", "AWS", "DJUP", "POSITION", "UTC", "TWS", "TWA", "VMG", "STW", "VATTENTEMP"
};

const char* enheter[] = {
  "knop", "grader", "grader", "knop", "meter", "", "", "knop", "grader", "knop", "knop", "C"
};

// Ljudlarm bevakar SOG och COG.
const bool kravsForLarm[] = {
  true, true, false, false, false, false, false, false, false, false, false, false
};

const uint16_t FARG_BAKGRUND = 0x0000;
const uint16_t FARG_TEXT = 0xFFFF;
const uint16_t FARG_ACCENT = 0x07FF;
const uint16_t FARG_VARNING = 0xFFE0;

HWCDC USBSerial;
I2SClass i2s;
es8311_handle_t ljudCodec = nullptr;

static_assert(ANTAL_INSTRUMENT <= 16, "NMEA mask too small");
static_assert(sizeof(rubriker) / sizeof(rubriker[0]) == ANTAL_INSTRUMENT, "Title count");
static_assert(sizeof(enheter) / sizeof(enheter[0]) == ANTAL_INSTRUMENT, "Unit count");
static_assert(sizeof(kravsForLarm) / sizeof(kravsForLarm[0]) == ANTAL_INSTRUMENT, "Alarm count");

// ---------- Skarm ----------

Arduino_DataBus* bus = new Arduino_ESP32QSPI(
  LCD_CS, LCD_SCLK,
  LCD_SDIO0, LCD_SDIO1,
  LCD_SDIO2, LCD_SDIO3
);

// Fysisk panel. Alla ritkommandon gar till bildbufferten nedan.
Arduino_CO5300* panel = new Arduino_CO5300(
  bus, LCD_RESET,
  0, LCD_WIDTH, LCD_HEIGHT,
  22, 0, 0, 0
);

// RGB565-bildbuffert: 410 x 502 x 2 = 411640 byte.
// Panelen far bara den fardigritade bilden via flush().
Arduino_GFX* gfx = new Arduino_Canvas(
  LCD_WIDTH, LCD_HEIGHT, panel
);

// ---------- Touch ----------

std::shared_ptr<Arduino_IIC_DriveBus> touchBus =
  std::make_shared<Arduino_HWIIC>(
    IIC_SDA, IIC_SCL, &Wire
  );

void touchInterrupt() {
  // Fingerstatus lases i huvudloopen.
}

std::unique_ptr<Arduino_IIC> touch(
  new Arduino_FT3x68(
    touchBus, FT3168_DEVICE_ADDRESS,
    DRIVEBUS_DEFAULT_VALUE, TP_INT, touchInterrupt
  )
);

// ---------- Instrumentdata ----------

struct Instrumentdata {
  uint32_t session;  // Kassera koade data fran tidigare driftlage.
  bool wifi;
  bool tcp;
  int natStatus;  // 1=ansluten, 0=vantar pa Wi-Fi, negativa tal=fel
  uint32_t antalSatser;
  uint32_t antalRelevanta;
  uint32_t felSatser;
  bool giltigt[ANTAL_INSTRUMENT];
  double varde[ANTAL_INSTRUMENT];
  bool harData[ANTAL_INSTRUMENT];
  uint32_t senastNy[ANTAL_INSTRUMENT];
  bool harStw;
  double stw;
  uint32_t senastStw;
  bool harHdg;
  double hdg;
  uint32_t senastHdg;
  bool harDirektVmg;
  double direktVmg;
  uint32_t senastDirektVmg;
  bool vmgBeraknad;
  double longitude;
  char utcDate[11];
  char utcTime[9];
};

QueueHandle_t dataKo = nullptr;
Instrumentdata senaste = {};

int sida = 0;
int forstoratInstrument = -1;  // Tillfallig vy; ingar inte i sidordningen.
bool touchFungerar = false;
bool ljudOK = false;
bool harSvar = false;
bool larmAktivt = false;
bool larmTystat = false;
bool sidaAndrad = false;

uint32_t starttid = 0;
uint32_t senasteSvar = 0;
uint32_t ljudFrame = 0;
bool omstartRedanGjort = false;
bool felsakertLage = false;
uint32_t bevakningSenastOK = 0;
uint32_t senasteAktivitet = 0;
TaskHandle_t natverksTask = nullptr;
std::atomic<bool> avstangningBegard{false};
std::atomic<bool> natverkStoppat{false};
std::atomic<bool> klockLage{false};
std::atomic<bool> wifiAvBekraftat{false};
std::atomic<uint32_t> natSession{0};
const uint32_t LAGESKNAPP_MS = 2000;
const uint8_t LJUS_NIVAER[] = {10, 30, 60, 100};
uint8_t ljusIndex = 3;
bool ljusKnappOK = false;
// AP_LIVE false = AP_DEBUG: servern (ap_server.py) loggar bara, skickar aldrig till N2K.
// Satt till true forst nar servern kan skicka skarpt och ar verifierad vid kaj.
#define AP_LIVE false
struct ApRequest { int command; uint32_t session; uint32_t created; };
QueueHandle_t apKo = nullptr;
std::atomic<bool> apBusy{false};
std::atomic<int> apStatus{0};
bool apValjSlag = false;
bool apArmerad = false;                // AUTO kraver tva tryck (armera + bekrafta)
std::atomic<int> apLagePa{-1};         // -1 okant, 0 standby, 1 auto (senast SKICKAT, ej bekraftat av pilot)
std::atomic<int> apLageMod{-1};        // -1 okant, 0 kurs, 1 vind (senast SKICKAT)
const int AP_ANTAL = 9;   // 8 = STATUS (lasning, andrar inget)
#if AP_LIVE
const char* apCommands[] = {
  "AP COURSE +1\n", "AP COURSE -1\n",
  "AP TACK PORT\n", "AP TACK STARBOARD\n",
  "AP ENGAGE\n", "AP STANDBY\n", "AP MODE COMPASS\n", "AP MODE WIND\n",
  "AP STATUS\n"
};
const char* apOkSvar = "OK SENT";
#else
const char* apCommands[] = {
  "AP_DEBUG COURSE +1\n", "AP_DEBUG COURSE -1\n",
  "AP_DEBUG TACK PORT\n", "AP_DEBUG TACK STARBOARD\n",
  "AP_DEBUG ENGAGE\n", "AP_DEBUG STANDBY\n",
  "AP_DEBUG MODE COMPASS\n", "AP_DEBUG MODE WIND\n",
  "AP STATUS\n"   // skrivskyddad: lasning av servern, andrar inget
};
const char* apOkSvar = "OK LOGGED";
#endif
const char* apStatusText[] = {
  "Redo", "Skickar...", "Loggat", "WiFi av / saknas",
  "Anslutning misslyckades", "Svar saknas: okant resultat",
  "Avbrutet", "Upptagen", "Server avvisade", "mDNS saknas"
};
bool harKlocktid = false;
uint32_t senasteTidssynk = 0;
const char* SVENSK_TIDSZON = "CET-1CEST,M3.5.0,M10.5.0/3";

// Fast, tradsaker loggring. Inga dynamiska String-allokeringar i loggen.
const int LOGG_ANTAL = 16, LOGG_BREDD = 54;
char handelser[LOGG_ANTAL][LOGG_BREDD] = {};
int loggNasta = 0, loggAntal = 0;
portMUX_TYPE loggLas = portMUX_INITIALIZER_UNLOCKED;

// ---------- Funktionsdeklarationer ----------

void textMitt(const char*, int, uint8_t, uint16_t);
uint32_t dataAlder(int);
bool dataAktuella(int);
int pilHojd();
void ritaOversikt();
void ritaForstorat();
void rutaText(const char*, int, int, int, uint8_t, uint16_t);
void ritaPil(int, bool);
void ritaDebug();
void loggHandelse(const char*, ...);
void uppdateraVmg(Instrumentdata&, uint32_t);
void ritaTopp(bool);
void ritaStatus();
void ritaVarde();
void ritaSida();
void natverksjobb(void*);
void uppdateraLarm();
void lasKnapp();
void ritaAP();
bool hdgAktuell();
void ritaApLage();
int apLageTraff(int, int);
int apTraff(int, int);
bool pmicLas(uint8_t, uint8_t&);
bool pmicSkriv(uint8_t, uint8_t);
bool startaLjusKnapp();
void lasLjusKnapp();
void vaxlaVariant(int riktning);
void navigeraSida(int riktning);
int instrumentForRuta(int ruta);
void vaxlaLage();
void ritaKlocka();
void synkaKlocktid();
bool nmeaEpoch(const char*, const char*, time_t&);
void lasTouch();
bool startaTouch();
bool startaLjud();
void spelaLjud();
void ritaFel();
void ritaStrom();
void registreraAktivitet();
void bevakaAnslutning();
void startaOm(bool automatisk);
void stangAv();
int aterhamtningsBeslut(uint32_t nu, uint32_t senastOK,
                       uint32_t aktivitet, bool frisk,
                       bool forsokt, bool fellage);

// UTC-kalender till Unix-tid, oberoende av vald lokal tidszon.
bool nmeaEpoch(const char* datum, const char* tid, time_t& epoch) {
  if (!datum || !tid || strlen(datum) != 10 || strlen(tid) != 8 ||
      datum[4] != '-' || datum[7] != '-' || tid[2] != ':' || tid[5] != ':') return false;
  for (int i = 0; i < 10; i++) {
    if (i == 4 || i == 7) continue;
    if (datum[i] < '0' || datum[i] > '9') return false;
  }
  for (int i = 0; i < 8; i++) {
    if (i == 2 || i == 5) continue;
    if (tid[i] < '0' || tid[i] > '9') return false;
  }
  int ar, manad, dag, timme, minut, sekund;
  if (sscanf(datum, "%d-%d-%d", &ar, &manad, &dag) != 3 ||
      sscanf(tid, "%d:%d:%d", &timme, &minut, &sekund) != 3) return false;
  if (ar < 1970 || ar > 2099 || manad < 1 || manad > 12 || dag < 1 ||
      timme > 23 || minut > 59 || sekund > 60) return false;
  const int dagar[] = {31,28,31,30,31,30,31,31,30,31,30,31};
  bool skottar = ar % 4 == 0 && (ar % 100 != 0 || ar % 400 == 0);
  if (dag > dagar[manad - 1] + (manad == 2 && skottar ? 1 : 0)) return false;
  int64_t antalDagar = 0;
  for (int y = 1970; y < ar; y++) {
    antalDagar += 365 + (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
  }
  for (int m = 1; m < manad; m++) antalDagar += dagar[m - 1] + (m == 2 && skottar ? 1 : 0);
  antalDagar += dag - 1;
  int64_t sekunder = antalDagar * 86400 + timme * 3600 + minut * 60 + (sekund == 60 ? 59 : sekund);
  epoch = (time_t)sekunder;
  return (int64_t)epoch == sekunder;
}

void synkaKlocktid() {
  if (klockLage.load() || !harSvar || !senaste.harData[6] ||
      !senaste.giltigt[6] || dataAlder(6) >= LARMGRANS_MS) return;
  if (harKlocktid && millis() - senasteTidssynk < 60000) return;
  time_t utc;
  if (!nmeaEpoch(senaste.utcDate, senaste.utcTime, utc)) return;
  uint32_t alder = dataAlder(6);
  struct timeval tv = {};
  tv.tv_sec = utc + alder / 1000;
  tv.tv_usec = (alder % 1000) * 1000;
  if (settimeofday(&tv, nullptr) == 0) {
    bool forstaSynk = !harKlocktid;
    harKlocktid = true;
    senasteTidssynk = millis();
    if (forstaSynk) loggHandelse("Klocktid synkad fran NMEA UTC");
  }
}

int instrumentForRuta(int ruta) {
  if (ruta < 0 || ruta >= 6 || aktivVariant >= VARIANT_BATTERI) return -1;
  return variantInstrument[aktivVariant][ruta];
}

void vaxlaVariant(int riktning) {
  apValjSlag = false;
  apArmerad = false;
  aktivVariant = (aktivVariant + riktning + ANTAL_VARIANTER) % ANTAL_VARIANTER;
  forstoratInstrument = -1;
  sida = aktivVariant == VARIANT_SERVICE ? STATUS_SIDA : OVERSIKT_SIDA;
  sidaAndrad = true;
  registreraAktivitet();
  loggHandelse("Prototyp 2: %s", variantNamn[aktivVariant]);
}

void navigeraSida(int riktning) {
  if (aktivVariant == VARIANT_SERVICE) {
    // Status, anslutning, strom och debug bildar en egen grupp.
    sida = STATUS_SIDA + (sida - STATUS_SIDA + riktning + ANTAL_SIDOR - 1) % (ANTAL_SIDOR - 1);
    sidaAndrad = true;
  } else {
    vaxlaVariant(riktning);
  }
}

void vaxlaLage() {
  apValjSlag = false;
  apArmerad = false;
  // Tidsmottagning ar normalt redan behandlad i huvudloopen.
  synkaKlocktid();
  bool visaKlocka = !klockLage.load();
  natSession.fetch_add(1);
  klockLage.store(visaKlocka);
  forstoratInstrument = -1;
  sida = aktivVariant == VARIANT_SERVICE ? STATUS_SIDA : OVERSIKT_SIDA;
  sidaAndrad = true;
  larmAktivt = false;
  larmTystat = false;
  ljudFrame = 0;
  felsakertLage = false;
  omstartRedanGjort = false;
  omstartsMarkering = 0;
  harSvar = false;
  senaste = {};
  starttid = bevakningSenastOK = senasteAktivitet = millis();
  digitalWrite(HOGTALARE_ENABLE, !visaKlocka && ljudOK ? HIGH : LOW);
  loggHandelse(visaKlocka ? "Klocklage: stanger WiFi, pausar datalarm" :
                         "Seglingslage: startar WiFi och NMEA");
}

// PMIC-lasning sker i huvudloopen tillsammans med touch, aldrig i natverkstasken.
bool pmicLas(uint8_t reg, uint8_t& value) {
  Wire.beginTransmission(0x34);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 ||
      Wire.requestFrom((uint8_t)0x34, (uint8_t)1) != 1) return false;
  value = Wire.read();
  return true;
}

bool pmicSkriv(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(0x34);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool startaLjusKnapp() {
  uint8_t chip, enable;
  if (!pmicLas(0x03, chip) || chip != 0x4A || !pmicLas(0x41, enable)) return false;
  // AXP2101: IRQ enable 2 bit 3 = PWR short press. Andra IRQ-bitar behalls.
  // Statusregistret ar write-one-to-clear: rensa bara korttrycksflaggan.
  return pmicSkriv(0x41, enable | 0x08) && pmicSkriv(0x49, 0x08);
}

void lasLjusKnapp() {
  static uint32_t senasteLasning = 0;
  if (!ljusKnappOK || millis() - senasteLasning < 50) return;
  senasteLasning = millis();
  uint8_t status;
  if (!pmicLas(0x49, status) || !(status & 0x08)) return;
  if (!pmicSkriv(0x49, 0x08)) return;
  ljusIndex = (ljusIndex + 1) % (sizeof(LJUS_NIVAER) / sizeof(LJUS_NIVAER[0]));
  panel->setBrightness((uint8_t)((LJUS_NIVAER[ljusIndex] * 255U + 50U) / 100U));
  registreraAktivitet();
  loggHandelse("Ljusstyrka: %u procent", LJUS_NIVAER[ljusIndex]);
}

void apBestall(int command) {
  if (command < 0 || command >= AP_ANTAL) return;
  if (apBusy.load()) return;
  bool tyst = command == 8;   // statusfragan ska inte skriva over knappstatusen
  if (klockLage.load() || avstangningBegard.load() || WiFi.status() != WL_CONNECTED) {
    if (!tyst) apStatus.store(3);
    return;
  }
  if (!apKo) { if (!tyst) apStatus.store(6); return; }
  apBusy.store(true);
  if (!tyst) apStatus.store(1);
  ApRequest request{command, natSession.load(), millis()};
  if (xQueueSend(apKo, &request, 0) != pdTRUE) {
    if (!tyst) apStatus.store(7);
    apBusy.store(false);
  }
}

// Called only by the existing network task: no socket operations in UI task.
void apNatverk(IPAddress ip) {
  ApRequest request;
  if (!apKo || xQueueReceive(apKo, &request, 0) != pdTRUE) return;
  int result = 6;
  WiFiClient client;
  bool valid = !klockLage.load() && !avstangningBegard.load() &&
               request.session == natSession.load() &&
               millis() - request.created < 1200;
  if (valid && WiFi.status() != WL_CONNECTED) result = 3;
  else if (valid && ip == IPAddress(0, 0, 0, 0)) result = 9;
  else if (valid) {
    result = 4;
    if (client.connect(ip, 10111, 400)) {
      // Recheck after connect; an old command must not survive a mode switch.
      valid = !klockLage.load() && !avstangningBegard.load() &&
              request.session == natSession.load() &&
              millis() - request.created < 1200 && WiFi.status() == WL_CONNECTED;
      result = 6;
      if (valid) {
        client.setTimeout(1); // NetworkClient write timeout, seconds.
        const char* command = apCommands[request.command];
        result = 5; // Once writing starts, lack of ACK means unknown result.
        if (client.write((const uint8_t*)command, strlen(command)) == strlen(command)) {
          char reply[64] = {};
          size_t length = 0;
          uint32_t started = millis();
          while (millis() - started < 600 && !klockLage.load() &&
                 !avstangningBegard.load() && request.session == natSession.load()) {
            if (client.available()) {
              int ch = client.read();
              if (ch == '\n') {
                reply[length] = 0;
                // Svar: "<OK> ON=0|1 MODE=0|1" (STATUS: "OK STATUS ON=.. MODE=..")
                const char* forvantat = request.command == 8 ? "OK STATUS" : apOkSvar;
                size_t fl = strlen(forvantat);
                bool ok = strncmp(reply, forvantat, fl) == 0 && (reply[fl] == 0 || reply[fl] == ' ');
                result = ok ? 2 : 8;
                if (ok) {  // Lage kommer fran servern, inte fran vad vi skickade.
                  const char* on = strstr(reply, " ON=");
                  const char* md = strstr(reply, " MODE=");
                  apLagePa.store(on ? (on[4] == '1' ? 1 : on[4] == '0' ? 0 : -1) : -1);
                  apLageMod.store(md ? (md[6] == '1' ? 1 : md[6] == '0' ? 0 : -1) : -1);
                }
                break;
              }
              if (ch >= 0 && ch != '\r') {
                if (length >= sizeof(reply) - 1) { result = 8; break; }
                reply[length++] = (char)ch;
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
  if (request.command == 8) {
    if (result != 2) { apLagePa.store(-1); apLageMod.store(-1); }  // ingen status = okant
    apBusy.store(false);
    return;
  }
  loggHandelse("AP DEBUG %d: %s", request.command, apStatusText[result]);
  if (result != 2 && request.command >= 4) { apLagePa.store(-1); apLageMod.store(-1); }  // okant utfall
  apStatus.store(result);
  apBusy.store(false);
}

int apTraff(int x, int y) {
  if (x >= 35 && x < 375 && y >= 285 && y < 350) return 0;
  if (x >= 35 && x < 190 && y >= 365 && y < 430) return 1;
  if (x >= 220 && x < 375 && y >= 365 && y < 430) return 2;
  return -1;
}

// Sida AV/PA + lage: 0 STANDBY, 1 AUTO, 2 KURS, 3 VIND
int apLageTraff(int x, int y) {
  if (x >= 35 && x < 190 && y >= 285 && y < 350) return 0;
  if (x >= 220 && x < 375 && y >= 285 && y < 350) return 1;
  if (x >= 35 && x < 190 && y >= 365 && y < 430) return 2;
  if (x >= 220 && x < 375 && y >= 365 && y < 430) return 3;
  return -1;
}

void ritaApLage() {
  textMitt("AUTOPILOT", 100, 4, FARG_ACCENT);
  int pa = apLagePa.load(), mod = apLageMod.load();
  textMitt(pa == 1 ? "AUTO" : pa == 0 ? "STANDBY" : "OKANT", 165, 6, pa == 1 ? FARG_TEXT : 0xAD55);
  textMitt(mod == 0 ? "KURS" : mod == 1 ? "VIND" : "LAGE OKANT", 235, 4, FARG_ACCENT);
  textMitt("Status fran AP-servern (debug)", 265, 2, FARG_VARNING);
  gfx->drawRoundRect(35, 285, 155, 65, 10, FARG_ACCENT);
  gfx->drawRoundRect(220, 285, 155, 65, 10, apArmerad ? FARG_VARNING : FARG_ACCENT);
  gfx->drawRoundRect(35, 365, 155, 65, 10, mod == 0 ? FARG_VARNING : FARG_ACCENT);
  gfx->drawRoundRect(220, 365, 155, 65, 10, mod == 1 ? FARG_VARNING : FARG_ACCENT);
  rutaText("STANDBY", 35, 305, 155, 2, FARG_TEXT);
  rutaText(apArmerad ? "BEKRAFTA" : "AUTO", 220, apArmerad ? 305 : 300, 155, apArmerad ? 2 : 3, FARG_TEXT);
  rutaText("KURS", 35, 385, 155, 3, FARG_TEXT);
  rutaText("VIND", 220, 385, 155, 3, FARG_TEXT);
  textMitt("DEBUG rut.local:10111", 450, 2, FARG_VARNING);
  textMitt(apStatusText[apStatus.load()], 480, 2, FARG_ACCENT);
}

void ritaAP() {
  textMitt("HDG", 100, 4, FARG_ACCENT);
  char text[24];
  bool aktuell = hdgAktuell();
  if (aktuell) snprintf(text, sizeof(text), "%.0f", senaste.hdg >= 359.5 ? 0 : senaste.hdg);
  else snprintf(text, sizeof(text), "---");
  textMitt(text, 165, 10, aktuell ? FARG_TEXT : 0xF800);
  textMitt("grader", 250, 2, 0xAD55);
  gfx->drawRoundRect(35, 285, 340, 65, 10, FARG_ACCENT);
  textMitt(apValjSlag ? "AVBRYT" : "TACK", 305, 4, FARG_TEXT);
  gfx->drawRoundRect(35, 365, 155, 65, 10, FARG_ACCENT);
  gfx->drawRoundRect(220, 365, 155, 65, 10, FARG_ACCENT);
  rutaText(apValjSlag ? "BABORD" : "+1", 35, 385, 155, apValjSlag ? 2 : 4, FARG_TEXT);
  rutaText(apValjSlag ? "STYRBORD" : "-1", 220, 385, 155, apValjSlag ? 2 : 4, FARG_TEXT);
  textMitt("DEBUG rut.local:10111", 450, 2, FARG_VARNING);
  textMitt(apStatusText[apStatus.load()], 480, 2, FARG_ACCENT);
}

void ritaKlocka() {
  textMitt("KLOCKA", 65, 5, FARG_ACCENT);
  if (harKlocktid) {
    time_t nu = time(nullptr);
    struct tm lokal = {};
    localtime_r(&nu, &lokal);
    const char* veckodagar[] = {"SONDAG","MANDAG","TISDAG","ONSDAG","TORSDAG","FREDAG","LORDAG"};
    char tid[8], datum[16], sekunder[8];
    strftime(tid, sizeof(tid), "%H:%M", &lokal);
    strftime(datum, sizeof(datum), "%Y-%m-%d", &lokal);
    strftime(sekunder, sizeof(sekunder), "%S", &lokal);
    textMitt(veckodagar[lokal.tm_wday], 145, 3, FARG_ACCENT);
    textMitt(tid, 225, 12, FARG_TEXT);
    textMitt(sekunder, 335, 4, 0xAD55);
    textMitt(datum, 390, 3, FARG_TEXT);
  } else {
    textMitt("--:--", 225, 12, FARG_TEXT);
    textMitt("Tid saknas", 360, 3, FARG_VARNING);
    textMitt("Hamta tid i seglingslage", 400, 2, FARG_TEXT);
  }
  char wifiRad[40];
  snprintf(wifiRad, sizeof(wifiRad), "%s | Ljus %u%%", wifiAvBekraftat.load() ? "WiFi av" : "WiFi stangs av", LJUS_NIVAER[ljusIndex]);
  textMitt(wifiRad, 440, 2, FARG_ACCENT);
  textMitt("BOOT 2 s: segling", 475, 2, 0x8410);
}

void loggHandelse(const char* format, ...) {
  char meddelande[LOGG_BREDD] = {};
  va_list args;
  va_start(args, format);
  vsnprintf(meddelande, sizeof(meddelande), format, args);
  va_end(args);
  for (char* c = meddelande; *c; c++) if (*c == '\n' || *c == '\r') *c = ' ';
  char rad[LOGG_BREDD] = {};
  snprintf(rad, sizeof(rad), "%7u %.40s", (unsigned int)(millis() / 1000), meddelande);
  portENTER_CRITICAL(&loggLas);
  memcpy(handelser[loggNasta], rad, sizeof(rad));
  loggNasta = (loggNasta + 1) % LOGG_ANTAL;
  if (loggAntal < LOGG_ANTAL) loggAntal++;
  portEXIT_CRITICAL(&loggLas);
  USBSerial.println(meddelande);
}

void ritaDebug() {
  char rad[64];
  snprintf(rad, sizeof(rad), "WiFi:%s TCP:%s", WiFi.status() == WL_CONNECTED ? "OK" : "FEL", senaste.tcp ? "OK" : "FEL");
  textMitt(rad, 157, 2, FARG_TEXT);
  snprintf(rad, sizeof(rad), "NMEA:%lu Fel:%lu", (unsigned long)senaste.antalSatser, (unsigned long)senaste.felSatser);
  textMitt(rad, 185, 2, FARG_TEXT);
  textMitt(!dataAktuella(VMG_INDEX) ? "VMG: saknas" :
           senaste.vmgBeraknad ? "VMG: STW x cos(TWA)" : "VMG: VPW", 208, 1, FARG_ACCENT);
  char rader[9][LOGG_BREDD];
  int antal;
  portENTER_CRITICAL(&loggLas);
  antal = loggAntal < 9 ? loggAntal : 9;
  for (int i = 0; i < antal; i++) {
    int index = (loggNasta - antal + i + LOGG_ANTAL) % LOGG_ANTAL;
    memcpy(rader[i], handelser[index], LOGG_BREDD);
  }
  portEXIT_CRITICAL(&loggLas);
  gfx->setTextSize(1);
  gfx->setTextWrap(false);
  gfx->setTextColor(FARG_TEXT);
  for (int i = 0; i < antal; i++) {
    gfx->setCursor(36, 225 + i * 24);
    gfx->print(rader[i]);
  }
  snprintf(rad, sizeof(rad), "Dataalder SOG:%lus COG:%lus",
    (unsigned long)(dataAlder(0) / 1000), (unsigned long)(dataAlder(1) / 1000));
  textMitt(rad, 435, 1, FARG_TEXT);
  if (felsakertLage) {
    uint32_t forflutet = millis() - senasteAktivitet;
    uint32_t kvar = forflutet < AVSTANGNING_EFTER_MS ? (AVSTANGNING_EFTER_MS - forflutet + 999) / 1000 : 0;
    snprintf(rad, sizeof(rad), "Larm:%s Av om:%lus", larmAktivt ? (larmTystat ? "tystat" : "AKTIVT") : "beredskap", (unsigned long)kvar);
  } else {
    snprintf(rad, sizeof(rad), "Larm:%s Omstart:%s", larmAktivt ? (larmTystat ? "tystat" : "AKTIVT") : "beredskap", omstartRedanGjort ? "gjord" : "beredskap");
  }
  textMitt(rad, 448, 1, FARG_ACCENT);
}

int pilHojd() {
  return 43;  // Gemensam toppnavigation, aven pa oversikten.
}

// ---------- Textritning ----------

void textMitt(const char* text, int y,
              uint8_t storlek, uint16_t farg) {
  gfx->setTextSize(storlek);
  gfx->setTextColor(farg);
  gfx->setTextWrap(false);

  int bredd = (int)strlen(text) * 6 * storlek;
  int x = (gfx->width() - bredd) / 2;
  if (x < 0) x = 0;

  gfx->setCursor(x, y);
  gfx->print(text);
}

uint32_t dataAlder(int index) {
  uint32_t tid = senaste.harData[index]
    ? senaste.senastNy[index]
    : starttid;

  return millis() - tid;
}

// ---------- Visning med toppnavigation ----------

bool dataAktuella(int index) {
  return WiFi.status() == WL_CONNECTED && harSvar &&
    millis() - senasteSvar < 10000 && senaste.wifi && senaste.tcp &&
    senaste.harData[index] && senaste.giltigt[index] &&
    dataAlder(index) < LARMGRANS_MS;
}

bool hdgAktuell() {
  return WiFi.status() == WL_CONNECTED && harSvar &&
    millis() - senasteSvar < 10000 && senaste.wifi && senaste.tcp &&
    senaste.harHdg && millis() - senaste.senastHdg < LARMGRANS_MS;
}

void ritaPil(int cx, bool vanster) {
  const int cy = pilHojd();
  for (int i = -1; i <= 1; i++) {
    if (vanster) {
      gfx->drawLine(cx + 5 + i, cy - 11, cx - 6 + i, cy, FARG_ACCENT);
      gfx->drawLine(cx - 6 + i, cy, cx + 5 + i, cy + 11, FARG_ACCENT);
    } else {
      gfx->drawLine(cx - 5 + i, cy - 11, cx + 6 + i, cy, FARG_ACCENT);
      gfx->drawLine(cx + 6 + i, cy, cx - 5 + i, cy + 11, FARG_ACCENT);
    }
  }
}

void ritaTopp(bool) {
  textMitt(variantNamn[aktivVariant], 8, 2, FARG_ACCENT);
  if (forstoratInstrument < 0) {
    ritaPil(44, true);
    ritaPil(gfx->width() - 44, false);
  }

  textMitt("NoRLIN-34 RUT", 32, 3, FARG_ACCENT);
}

void ritaStatus() {
  bool ansluten = WiFi.status() == WL_CONNECTED;
  char rad[80];
  String namn = ansluten ? WiFi.SSID() : "-";
  if (namn.length() > 23) namn = namn.substring(0, 20) + "...";
  String wifiRad = String("Wi-Fi: ") + namn;
  textMitt(wifiRad.c_str(), 160, 2, FARG_TEXT);

  textMitt("Egen IP", 195, 2, FARG_TEXT);
  String ip = ansluten ? WiFi.localIP().toString() : "-";
  textMitt(ip.c_str(), 222, 3, FARG_ACCENT);

  textMitt("Server TCP", 267, 2, FARG_TEXT);
  textMitt(serverAdress, 294, 2, FARG_ACCENT);

  if (ansluten) snprintf(rad, sizeof(rad), "Wi-Fi: %ld dBm", (long)WiFi.RSSI());
  else snprintf(rad, sizeof(rad), "Wi-Fi: NOT OK");
  textMitt(rad, 326, 2, FARG_TEXT);

  snprintf(rad, sizeof(rad), "SOG:%lus COG:%lus",
           (unsigned long)(dataAlder(0) / 1000),
           (unsigned long)(dataAlder(1) / 1000));
  textMitt(rad, 353, 2, FARG_TEXT);

  textMitt(larmAktivt ? (larmTystat ? "Larm: tystat" : "Larm: aktivt") :
           "Larmgrans: 5 s", 383, 2, larmAktivt ? FARG_VARNING : FARG_TEXT);
  textMitt(!touchFungerar ? "Touchfel" :
           !ljudOK ? "Ljudfel" : "BOOT: byt lage / tysta", 412, 2,
           touchFungerar && ljudOK ? FARG_TEXT : FARG_VARNING);
  snprintf(rad, sizeof(rad), "PWR: ljus %u%% | %s", LJUS_NIVAER[ljusIndex], ljusKnappOK ? "OK" : "ej startad");
  textMitt(rad, 440, 1, FARG_ACCENT);
}

// Ren beslutsfunktion, aven testbar utan hardvara.
// 0=vanta, 1=frisk, 2=starta om, 3=visa fel, 4=stang av.
int aterhamtningsBeslut(uint32_t nu, uint32_t senastOK,
                       uint32_t aktivitet, bool frisk,
                       bool forsokt, bool fellage) {
  if (frisk) return 1;
  if (fellage) return (uint32_t)(nu - aktivitet) >= AVSTANGNING_EFTER_MS ? 4 : 0;
  if ((uint32_t)(nu - senastOK) < OMSTART_EFTER_MS) return 0;
  return forsokt ? 3 : 2;
}

void registreraAktivitet() {
  senasteAktivitet = millis();
}

void startaOm(bool automatisk) {
  omstartsMarkering = automatisk ? OMSTART_MARKOR : 0;
  digitalWrite(HOGTALARE_ENABLE, LOW);
  loggHandelse(automatisk ? "60 s utan anslutning/data: automatisk omstart."
                              : "Manuell omstart.");
  delay(50);
  ESP.restart();  // Full ESP32-reset; bryter inte batteri/USB fysiskt.
}

void stangAv() {
  loggHandelse("Stanger av via AXP2101.");
  // Lat tasken avsluta sjalv, sa att inga WiFi-las lamnas tagna.
  avstangningBegard.store(true);
  digitalWrite(HOGTALARE_ENABLE, LOW);
  uint32_t stoppStart = millis();
  while (!natverkStoppat.load() && millis() - stoppStart < 4000) delay(10);
  gfx->fillScreen(FARG_BAKGRUND);
  textMitt("Stanger av...", 210, 3, FARG_ACCENT);
  gfx->flush();
  delay(300);
  gfx->fillScreen(FARG_BAKGRUND);
  gfx->flush();
  panel->displayOff();
  omstartsMarkering = 0;

  // AXP2101, I2C 0x34: COMMON_CONFIG 0x10, bit 0 = soft power-off.
  // Las-modifiera-skriv behaller alla andra strominstallningar.
  Wire.beginTransmission(0x34);
  Wire.write(0x10);
  if (Wire.endTransmission(false) == 0 &&
      Wire.requestFrom((uint8_t)0x34, (uint8_t)1) == 1) {
    uint8_t config = Wire.read();
    Wire.beginTransmission(0x34);
    Wire.write(0x10);
    Wire.write((uint8_t)(config | 0x01));
    if (Wire.endTransmission() != 0) loggHandelse("AXP2101 avstangning misslyckades.");
  } else {
    loggHandelse("AXP2101 svarar inte; anvander deep sleep.");
  }
  delay(500);
  // Om USB fortfarande matar processorn: sov utan tidsstyrd aterstart.
  // BOOT ar reservvackning fran detta lage. PWR startar efter PMIC-avstangning.
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0);
  rtc_gpio_pullup_en(GPIO_NUM_0);
  rtc_gpio_pulldown_dis(GPIO_NUM_0);
  esp_deep_sleep_start();
}

void bevakaAnslutning() {
  if (klockLage.load()) return;
  uint32_t nu = millis();
  bool frisk = true;
  uint32_t aldstaData = 0;
  for (int i = 0; i < ANTAL_INSTRUMENT; i++) {
    if (!kravsForLarm[i]) continue;
    if (!dataAktuella(i)) frisk = false;
    uint32_t alder = dataAlder(i);
    if (alder > aldstaData) aldstaData = alder;
  }
  if (frisk) bevakningSenastOK = nu - aldstaData;

  int beslut = aterhamtningsBeslut(nu, bevakningSenastOK,
    senasteAktivitet, frisk, omstartRedanGjort, felsakertLage);
  if (beslut == 1) {
    if (felsakertLage) {
      loggHandelse("Data ater: automatisk avstangning avbruten.");
      if (sida == FEL_SIDA) {
        aktivVariant = variantForeFel;
        sida = aktivVariant == VARIANT_SERVICE ? STATUS_SIDA : OVERSIKT_SIDA;
      }
      sidaAndrad = true;
    }
    felsakertLage = false;
    omstartRedanGjort = false;
    omstartsMarkering = 0;
  } else if (beslut == 2) {
    startaOm(true);
  } else if (beslut == 3) {
    felsakertLage = true;
    senasteAktivitet = nu;
    forstoratInstrument = -1;
    variantForeFel = aktivVariant;
    aktivVariant = VARIANT_SERVICE;
    sida = FEL_SIDA;
    sidaAndrad = true;
    loggHandelse("Fortfarande inga data efter omstart. Visar felsida.");
  } else if (beslut == 4) {
    stangAv();
  }
}

void ritaFel() {
  bool wifiOK = WiFi.status() == WL_CONNECTED;
  bool dataOK = dataAktuella(0) && dataAktuella(1);
  textMitt(wifiOK ? "WiFi status: OK" : "WiFi status: NOT OK", 175, 2,
           wifiOK ? FARG_TEXT : FARG_VARNING);
  textMitt(dataOK ? "NMEA status: OK" : "NMEA status: NOT OK", 215, 2,
           dataOK ? FARG_TEXT : FARG_VARNING);
  textMitt("Signal K: ej anvand", 255, 2, FARG_TEXT);
  // Denna version laser NMEA over TCP, inte Signal K-API:t.
  textMitt(senaste.tcp && wifiOK ? "TCP: ansluten" : "TCP: ej ansluten", 295, 2, FARG_TEXT);
  textMitt(serverAdress, 330, 2, FARG_ACCENT);
  if (felsakertLage) {
    uint32_t kvar = AVSTANGNING_EFTER_MS -
      min((uint32_t)(millis() - senasteAktivitet), AVSTANGNING_EFTER_MS);
    char rad[40];
    snprintf(rad, sizeof(rad), "Stanger av om %lu s", (unsigned long)((kvar + 999) / 1000));
    textMitt(rad, 375, 2, FARG_VARNING);
    textMitt("Tryck forlanger tiden", 410, 2, FARG_TEXT);
  }
}

void ritaStrom() {
  gfx->drawRoundRect(35, 180, gfx->width() - 70, 80, 12, FARG_ACCENT);
  textMitt("STARTA OM", 208, 3, FARG_TEXT);
  gfx->drawRoundRect(35, 290, gfx->width() - 70, 80, 12, FARG_VARNING);
  textMitt("STANG AV", 318, 3, FARG_TEXT);
  if (felsakertLage) {
    uint32_t kvar = AVSTANGNING_EFTER_MS -
      min((uint32_t)(millis() - senasteAktivitet), AVSTANGNING_EFTER_MS);
    char rad[40];
    snprintf(rad, sizeof(rad), "Automatiskt av om %lu s", (unsigned long)((kvar + 999) / 1000));
    textMitt(rad, 410, 2, FARG_VARNING);
  }
}

// Textcentrering inom en ruta. Bredden begransar automatiskt textstorleken.
void rutaText(const char* text, int x, int y, int bredd,
              uint8_t storlek, uint16_t farg) {
  while ((int)strlen(text) * 6 * storlek > bredd - 20 && storlek > 1) storlek--;
  int textbredd = (int)strlen(text) * 6 * storlek;
  gfx->setTextSize(storlek);
  gfx->setTextWrap(false);
  gfx->setTextColor(farg);
  gfx->setCursor(x + (bredd - textbredd) / 2, y);
  gfx->print(text);
}

void ritaOversikt() {
  const uint16_t linje = 0x4208;
  const uint16_t enhetsFarg = 0xAD55;
  const int kolumnbredd = GRID_BREDD / 2;
  const int botten = GRID_TOPP + 3 * GRID_RADHOJD;
  gfx->drawLine(GRID_VANSTER, GRID_TOPP, GRID_VANSTER + GRID_BREDD, GRID_TOPP, linje);
  gfx->drawLine(GRID_VANSTER + kolumnbredd, GRID_TOPP,
                GRID_VANSTER + kolumnbredd, botten, linje);
  for (int rad = 1; rad < 3; rad++) {
    int y = GRID_TOPP + rad * GRID_RADHOJD;
    gfx->drawLine(GRID_VANSTER, y, GRID_VANSTER + GRID_BREDD, y, linje);
  }
  for (int ruta = 0; ruta < 6; ruta++) {
    int index = instrumentForRuta(ruta);
    int x = GRID_VANSTER + (ruta % 2) * kolumnbredd;
    int y = GRID_TOPP + (ruta / 2) * GRID_RADHOJD;
    bool aktuell = dataAktuella(index);
    rutaText(rubriker[index], x, y + 10, kolumnbredd, 3, FARG_ACCENT);
    char text[24];
    if (!aktuell) snprintf(text, sizeof(text), "---");
    else if (index == 1 || index == TWA_INDEX || index == 2) {
      // Rundning av COG 359.9 far inte ge 360 pa skarmen.
      double varde = index == 1 && senaste.varde[index] >= 359.5 ? 0 : senaste.varde[index];
      snprintf(text, sizeof(text), "%.0f", varde);
    } else snprintf(text, sizeof(text), "%.1f", senaste.varde[index]);
    uint8_t storlek = 8;
    while ((int)strlen(text) * 6 * storlek > kolumnbredd - 20 && storlek > 1) storlek--;
    rutaText(text, x, y + 70 - 4 * storlek, kolumnbredd,
             storlek, aktuell ? FARG_TEXT : 0xF800);
    rutaText(enheter[index], x, y + 103, kolumnbredd, 2, enhetsFarg);
  }
}

void ritaForstorat() {
  int index = forstoratInstrument;
  bool aktuell = dataAktuella(index);
  ritaTopp(aktuell);
  uint8_t rubrikStorlek = 5;
  while ((int)strlen(rubriker[index]) * 6 * rubrikStorlek > gfx->width() - 30 && rubrikStorlek > 1) rubrikStorlek--;
  textMitt(rubriker[index], 105, rubrikStorlek, FARG_ACCENT);
  char text[24];
  if (!aktuell) snprintf(text, sizeof(text), "---");
  else if (index == 1 || index == TWA_INDEX || index == 2) {
    double varde = index == 1 && senaste.varde[index] >= 359.5 ? 0 : senaste.varde[index];
    snprintf(text, sizeof(text), "%.0f", varde);
  } else snprintf(text, sizeof(text), "%.1f", senaste.varde[index]);
  uint8_t storlek = 16;
  while ((int)strlen(text) * 6 * storlek > gfx->width() - 48 && storlek > 1) storlek--;
  textMitt(text, 270 - 4 * storlek, storlek, aktuell ? FARG_TEXT : 0xF800);
  textMitt(enheter[index], 385, 4, 0xAD55);
}

#include "Batteri.h"
#include "BatteriVy.h"

void ritaVarde() {
  // Rita hela bilden i bufferten; panelen far fortfarande en flush per tick.
  gfx->fillScreen(FARG_BAKGRUND);
  if (klockLage.load()) {
    ritaKlocka();
    return;
  }
  if (sida == OVERSIKT_SIDA && aktivVariant == VARIANT_BATTERI) { ritaBatteriRut(); return; }
  if (sida == OVERSIKT_SIDA && forstoratInstrument >= 0) {
    ritaForstorat();
    return;
  }
  if (sida == OVERSIKT_SIDA && aktivVariant == VARIANT_AP) {
    ritaTopp(dataAktuella(1));
    ritaAP();
    return;
  }
  if (sida == OVERSIKT_SIDA && aktivVariant == VARIANT_APLAGE) {
    ritaTopp(dataAktuella(1));
    ritaApLage();
    return;
  }
  bool ok = true;
  if (sida == OVERSIKT_SIDA) {
    for (int ruta = 0; ruta < 6; ruta++) {
      if (!dataAktuella(instrumentForRuta(ruta))) ok = false;
    }
  } else {
    for (int i = 0; i < ANTAL_INSTRUMENT; i++) {
      if (kravsForLarm[i] && !dataAktuella(i)) ok = false;
    }
  }
  ritaTopp(ok);
  if (sida == OVERSIKT_SIDA) {
    ritaOversikt();
  } else {
    textMitt(sidNamn[sida], 105, 4, FARG_ACCENT);
    if (sida == STATUS_SIDA) ritaStatus();
    else if (sida == FEL_SIDA) ritaFel();
    else if (sida == STROM_SIDA) ritaStrom();
    else if (sida == DEBUG_SIDA) ritaDebug();
  }
  char sidnummer[24];
  if (sida == OVERSIKT_SIDA) snprintf(sidnummer, sizeof(sidnummer), "%d / %d", aktivVariant + 1, ANTAL_VARIANTER);
  else snprintf(sidnummer, sizeof(sidnummer), "%d / %d", sida - STATUS_SIDA + 1, ANTAL_SIDOR - 1);
  textMitt(sidnummer, sida == OVERSIKT_SIDA ? 480 : 458, 2, 0x8410);
}

void ritaSida() {
  ritaVarde();
}

// BEGIN_NMEA_PARSER


int nmeaHex(char c);
bool nmeaNumber(const char* text, double& value);
void nmeaSet(NmeaDecoded& out, int index, double value);
bool nmeaCoordinate(const char*, const char*, bool, double&);
bool nmeaUtc(const char*, const char*, NmeaDecoded&);
bool decodeNmea(char* line, NmeaDecoded& out);

int nmeaHex(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

bool nmeaNumber(const char* text, double& value) {
  if (!text || !text[0]) return false;
  // Acceptera endast vanliga decimaltal.
  const char* p = text;
  if (*p == '-' || *p == '+') p++;
  bool digit = false;
  bool point = false;
  for (; *p; p++) {
    if (*p >= '0' && *p <= '9') {
      digit = true;
    } else if (*p == '.' && !point) {
      point = true;
    } else {
      return false;
    }
  }
  if (!digit) return false;
  char* end;
  value = strtod(text, &end);
  return *end == '\0' && isfinite(value);
}

void nmeaSet(NmeaDecoded& out, int index, double value) {
  out.values[index] = value;
  out.validMask |= (uint16_t)(1U << index);
  out.invalidMask &= (uint16_t)~(1U << index);
}

bool nmeaCoordinate(const char* raw, const char* hemisphere,
                    bool latitude, double& result) {
  double value;
  if (!nmeaNumber(raw, value) || value < 0) return false;
  double limit = latitude ? 9000.0 : 18000.0;
  if (value > limit) return false;
  int degrees = (int)(value / 100.0);
  double minutes = value - degrees * 100.0;
  if (minutes < 0 || minutes >= 60) return false;
  result = degrees + minutes / 60.0;
  if (result > (latitude ? 90.0 : 180.0)) return false;
  if (latitude) {
    if (strcmp(hemisphere, "S") == 0) result = -result;
    else if (strcmp(hemisphere, "N") != 0) return false;
  } else {
    if (strcmp(hemisphere, "W") == 0) result = -result;
    else if (strcmp(hemisphere, "E") != 0) return false;
  }
  return true;
}

bool nmeaUtc(const char* utc, const char* date, NmeaDecoded& out) {
  if (strlen(utc) < 6 || strlen(date) != 6) return false;
  for (int i = 0; i < 6; i++) {
    if (utc[i] < '0' || utc[i] > '9' ||
        date[i] < '0' || date[i] > '9') return false;
  }
  if (utc[6] != '\0') {
    if (utc[6] != '.' || utc[7] == '\0') return false;
    for (int i = 7; utc[i]; i++) {
      if (utc[i] < '0' || utc[i] > '9') return false;
    }
  }
  int hour = (utc[0] - '0') * 10 + utc[1] - '0';
  int minute = (utc[2] - '0') * 10 + utc[3] - '0';
  int second = (utc[4] - '0') * 10 + utc[5] - '0';
  int day = (date[0] - '0') * 10 + date[1] - '0';
  int month = (date[2] - '0') * 10 + date[3] - '0';
  int yy = (date[4] - '0') * 10 + date[5] - '0';
  int year = yy >= 80 ? 1900 + yy : 2000 + yy;
  if (hour > 23 || minute > 59 || second > 60 ||
      month < 1 || month > 12 || day < 1) return false;
  const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
  bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
  int maxDay = days[month - 1] + (month == 2 && leap ? 1 : 0);
  if (day > maxDay) return false;
  snprintf(out.utcDate, sizeof(out.utcDate), "%c%c%c%c-%c%c-%c%c",
           year >= 2000 ? '2' : '1', year >= 2000 ? '0' : '9',
           date[4], date[5], date[2], date[3], date[0], date[1]);
  snprintf(out.utcTime, sizeof(out.utcTime), "%c%c:%c%c:%c%c",
           utc[0], utc[1], utc[2], utc[3], utc[4], utc[5]);
  nmeaSet(out, 6, hour * 3600.0 + minute * 60.0 + second);
  return true;
}


bool decodeNmea(char* line, NmeaDecoded& out) {
  out = {};
  if (!line || line[0] != '$') return false;
  char* star = strchr(line, '*');
  if (!star || strlen(star + 1) != 2) return false;
  int h = nmeaHex(star[1]);
  int l = nmeaHex(star[2]);
  if (h < 0 || l < 0) return false;

  uint8_t checksum = 0;
  for (char* p = line + 1; p < star; p++) {
    checksum ^= (uint8_t)*p;
  }
  if (checksum != (uint8_t)((h << 4) | l)) return false;
  *star = '\0';

  // Dela vid kommatecken och bevara tomma falt.
  char* f[24];
  int count = 1;
  f[0] = line + 1;
  for (char* p = line + 1; *p; p++) {
    if (*p == ',') {
      *p = '\0';
      if (count >= 24) return false;
      f[count++] = p + 1;
    }
  }

  // Tillat olika talker-ID, exempelvis GP, GN och II.
  if (batParseRut(f,count)) return true;
  if (strlen(f[0]) != 5) return true;
  const char* type = f[0] + 2;
  // Panelen valjer rut-gotland.GP respektive rut-gotland.II.
  // Ra NMEA har talker-ID men saknar Signal K sourceId.
  bool navigation = strcmp(type, "RMC") == 0 || strcmp(type, "VTG") == 0;
  bool instrument = strcmp(type, "MWV") == 0 || strcmp(type, "VWR") == 0 ||
    strcmp(type, "DPT") == 0 || strcmp(type, "DBT") == 0 ||
    strcmp(type, "VWT") == 0 || strcmp(type, "VPW") == 0 ||
    strcmp(type, "VHW") == 0 || strcmp(type, "HDG") == 0;
  if (navigation && strncmp(f[0], "GP", 2) != 0) return true;
  if (instrument && strcmp(type, "HDG") != 0 && strncmp(f[0], "II", 2) != 0) return true;
  double value;

  if (strcmp(type, "RMC") == 0 && count >= 9) {
    if (count > 9) nmeaUtc(f[1], f[9], out);
    if (strcmp(f[2], "A") != 0 ||
        (count > 12 && strcmp(f[12], "N") == 0)) {
      out.invalidMask = 0x23;
      return true;
    }
    double latitude, longitude;
    if (nmeaCoordinate(f[3], f[4], true, latitude) &&
        nmeaCoordinate(f[5], f[6], false, longitude)) {
      nmeaSet(out, 5, latitude);
      out.longitude = longitude;
    }
    if (nmeaNumber(f[7], value) && value >= 0 && value <= 999.9) {
      nmeaSet(out, 0, value);
    }
    if (nmeaNumber(f[8], value) && value >= 0 && value <= 360) {
      nmeaSet(out, 1, value >= 359.95 ? 0 : value);
    }
  } else if (strcmp(type, "VTG") == 0 && count >= 9) {
    if (count > 9 && strcmp(f[9], "N") == 0) {
      out.invalidMask = 0x03;
      return true;
    }
    if (strcmp(f[2], "T") == 0 && nmeaNumber(f[1], value)
        && value >= 0 && value <= 360) {
      nmeaSet(out, 1, value >= 359.95 ? 0 : value);
    }
    bool speedOK = false;
    if (strcmp(f[6], "N") == 0 && nmeaNumber(f[5], value)) {
      speedOK = true;
    } else if (strcmp(f[8], "K") == 0 && nmeaNumber(f[7], value)) {
      value /= 1.852;
      speedOK = true;
    }
    if (speedOK && value >= 0 && value <= 999.9) {
      nmeaSet(out, 0, value);
    }
  } else if (strcmp(type, "MWV") == 0 && count >= 6) {
    bool sannVind = strcmp(f[2], "T") == 0;
    if (!sannVind && strcmp(f[2], "R") != 0) return true;
    int vinkelIndex = sannVind ? TWA_INDEX : 2;
    int fartIndex = sannVind ? TWS_INDEX : 3;
    if (strcmp(f[5], "A") != 0) {
      out.invalidMask = (uint16_t)((1U << vinkelIndex) | (1U << fartIndex));
      return true;
    }
    if (nmeaNumber(f[1], value) && value >= 0 && value <= 360) {
      if (value > 180) value -= 360;
      nmeaSet(out, vinkelIndex, value);
    }
    if (nmeaNumber(f[3], value)) {
      bool unitOK = true;
      if (strcmp(f[4], "M") == 0) value *= 1.94384;
      else if (strcmp(f[4], "K") == 0) value /= 1.852;
      else if (strcmp(f[4], "N") != 0) unitOK = false;
      if (unitOK && value >= 0 && value <= 999.9) {
        nmeaSet(out, fartIndex, value);
      }
    }
  } else if ((strcmp(type, "VWR") == 0 || strcmp(type, "VWT") == 0) && count >= 9) {
    bool sannVind = strcmp(type, "VWT") == 0;
    int vinkelIndex = sannVind ? TWA_INDEX : 2;
    int fartIndex = sannVind ? TWS_INDEX : 3;
    bool left = strcmp(f[2], "L") == 0;
    bool right = strcmp(f[2], "R") == 0;
    if ((left || right) && nmeaNumber(f[1], value)
        && value >= 0 && value <= 180) {
      nmeaSet(out, vinkelIndex, left ? -value : value);
    }
    bool speedOK = false;
    if (strcmp(f[4], "N") == 0 && nmeaNumber(f[3], value)) {
      speedOK = true;
    } else if (strcmp(f[6], "M") == 0 && nmeaNumber(f[5], value)) {
      value *= 1.94384;
      speedOK = true;
    } else if (strcmp(f[8], "K") == 0 && nmeaNumber(f[7], value)) {
      value /= 1.852;
      speedOK = true;
    }
    if (speedOK && value >= 0 && value <= 999.9) {
      nmeaSet(out, fartIndex, value);
    }
  } else if (strcmp(type, "VPW") == 0 && count >= 3) {
    // Vind-VMG: positiv mot vinden, negativ undan vinden.
    bool ok = false;
    if (strcmp(f[2], "N") == 0 && nmeaNumber(f[1], value)) ok = true;
    else if (count >= 5 && strcmp(f[4], "M") == 0 && nmeaNumber(f[3], value)) {
      value *= 1.94384;
      ok = true;
    }
    if (ok && fabs(value) <= 999.9) nmeaSet(out, VMG_INDEX, value);
    else out.invalidMask |= (uint16_t)(1U << VMG_INDEX);
  } else if (strcmp(type, "VHW") == 0 && count >= 9) {
    bool ok = false;
    if (strcmp(f[6], "N") == 0 && nmeaNumber(f[5], value)) ok = true;
    else if (strcmp(f[8], "K") == 0 && nmeaNumber(f[7], value)) {
      value /= 1.852;
      ok = true;
    }
    if (ok && value >= 0 && value <= 999.9) {
      out.harStw = true;
      out.stw = value;
      nmeaSet(out, STW_INDEX, value);
    } else out.invalidMask |= (uint16_t)(1U << STW_INDEX);
  } else if (strcmp(type, "HDG") == 0 && count >= 2) {
    // HDG: magnetisk heading i falt 1. Avvik/variation hanteras av kallan.
    if (nmeaNumber(f[1], value) && value >= 0 && value <= 360) {
      out.harHdg = true;
      out.hdg = value >= 359.5 ? 0 : value;
    }
  } else if (strcmp(type, "MTW") == 0 && count >= 3) {
    if (strcmp(f[2], "C") == 0 && nmeaNumber(f[1], value)) {
      nmeaSet(out, VATTENTEMP_INDEX, value);
    } else out.invalidMask |= (uint16_t)(1U << VATTENTEMP_INDEX);
  } else if (strcmp(type, "DPT") == 0 && count >= 2) {
    // Falt 1 ar djup under givaren. Offsetfalt ignoreras.
    if (nmeaNumber(f[1], value) && value >= 0) {
      nmeaSet(out, 4, value);
    }
  } else if (strcmp(type, "DBT") == 0 && count >= 7) {
    bool depthOK = false;
    if (strcmp(f[4], "m") == 0 && nmeaNumber(f[3], value)) {
      depthOK = true;
    } else if (strcmp(f[2], "f") == 0 && nmeaNumber(f[1], value)) {
      value *= 0.3048;
      depthOK = true;
    } else if (strcmp(f[6], "F") == 0 && nmeaNumber(f[5], value)) {
      value *= 1.8288;
      depthOK = true;
    }
    if (depthOK && value >= 0) nmeaSet(out, 4, value);
  }
  return true;
}
// END_NMEA_PARSER

void uppdateraVmg(Instrumentdata& data, uint32_t nu) {
  if (data.harDirektVmg && (uint32_t)(nu - data.senastDirektVmg) < LARMGRANS_MS) {
    data.varde[VMG_INDEX] = data.direktVmg;
    data.senastNy[VMG_INDEX] = data.senastDirektVmg;
    data.harData[VMG_INDEX] = data.giltigt[VMG_INDEX] = true;
    data.vmgBeraknad = false;
  } else if (data.harStw && (uint32_t)(nu - data.senastStw) < LARMGRANS_MS &&
             data.harData[TWA_INDEX] && data.giltigt[TWA_INDEX] &&
             (uint32_t)(nu - data.senastNy[TWA_INDEX]) < LARMGRANS_MS) {
    data.varde[VMG_INDEX] = data.stw * cos(data.varde[TWA_INDEX] * (3.14159265358979323846 / 180.0));
    // Upprepad berakning far aldrig fa gammalt underlag att se nytt ut.
    uint32_t alderStw = nu - data.senastStw;
    uint32_t alderTwa = nu - data.senastNy[TWA_INDEX];
    data.senastNy[VMG_INDEX] = nu - (alderStw > alderTwa ? alderStw : alderTwa);
    data.harData[VMG_INDEX] = data.giltigt[VMG_INDEX] = true;
    data.vmgBeraknad = true;
  } else {
    data.giltigt[VMG_INDEX] = false;
    data.vmgBeraknad = false;
  }
}

// ---------- NMEA TCP i bakgrunden ----------

void natverksjobb(void* parameter) {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(wifiNamn, wifiLosenord);

  char egetHostnamn[32];
  snprintf(
    egetHostnamn, sizeof(egetHostnamn),
    "seglingsklocka-%06lx",
    (unsigned long)(ESP.getEfuseMac() & 0xFFFFFFULL)
  );

  bool mdnsStartad = false;
  bool anslutningsForsokGjort = false;
  uint32_t senasteForsok = 0;
  uint32_t senastePublicering = 0;
  uint32_t senasteByte = 0;
  IPAddress serverIp(0, 0, 0, 0);
  WiFiClient klient;
  Instrumentdata nytt = {};

  char rad[256];
  size_t radLangd = 0;
  bool samlar = false;
  bool wifiLoggad = false, tidigareWifi = false;
  uint32_t aktivSession = natSession.load();
  nytt.session = aktivSession;
  bool radioAv = false;

  for (;;) {
    if (avstangningBegard.load()) {
      apNatverk(IPAddress(0, 0, 0, 0));
      klient.stop();
      if (mdnsStartad) MDNS.end();
      WiFi.mode(WIFI_OFF);
      natverkStoppat.store(true);
      vTaskDelete(nullptr);
      return;
    }
    // Bara natverkstasken andrar WiFi-lage, sa inga anslutningsanrop
    // kors samtidigt som radion stangs av. Eventuellt pagaende forsok har timeout.
    if (klockLage.load()) {
      apNatverk(IPAddress(0, 0, 0, 0));
      if (!radioAv) {
        klient.stop();
        if (mdnsStartad) MDNS.end();
        mdnsStartad = false;
        WiFi.setAutoReconnect(false);
        if (!WiFi.mode(WIFI_OFF)) {
          loggHandelse("WiFi avstangning misslyckades; provar igen");
          vTaskDelay(pdMS_TO_TICKS(100));
          continue;
        }
        radioAv = true;
        wifiAvBekraftat.store(true);
        loggHandelse("Klocklage: WiFi-radio avstangd");
      }
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;  // Ingen DNS, TCP, mottagning eller ateranslutning i klocklage.
    }
    if (radioAv || aktivSession != natSession.load()) {
      klient.stop();
      if (mdnsStartad) MDNS.end();
      mdnsStartad = false;
      serverIp = IPAddress(0, 0, 0, 0);
      anslutningsForsokGjort = false;
      samlar = false;
      radLangd = 0;
      wifiLoggad = false;
      aktivSession = natSession.load();
      nytt = {};
      nytt.session = aktivSession;
      WiFi.mode(WIFI_STA);
      WiFi.setAutoReconnect(true);
      WiFi.begin(wifiNamn, wifiLosenord);
      radioAv = false;
      wifiAvBekraftat.store(false);
      loggHandelse("WiFi aterstartat for seglingslage");
    }
    apNatverk(serverIp);
    nytt.wifi = WiFi.status() == WL_CONNECTED;
    if (!wifiLoggad || nytt.wifi != tidigareWifi) {
      if (nytt.wifi) loggHandelse("WiFi OK: %s", WiFi.localIP().toString().c_str());
      else loggHandelse("WiFi saknas; ateransluter till RUT");
      wifiLoggad = true;
      tidigareWifi = nytt.wifi;
    }

    if (!nytt.wifi) {
      klient.stop();
      if (mdnsStartad) MDNS.end();
      mdnsStartad = false;
      serverIp = IPAddress(0, 0, 0, 0);
      anslutningsForsokGjort = false;
      nytt.tcp = false;
      nytt.natStatus = 0;
      samlar = false;
      radLangd = 0;
    } else {
      // Las aven eventuella sista byte efter stangd anslutning.
      bool harAnslutning = klient.connected();
      bool harBuffradeByte = klient.available() > 0;

      if (!harAnslutning && !harBuffradeByte) {
        nytt.tcp = false;
        if (nytt.natStatus == 1) nytt.natStatus = -1;

        if (!anslutningsForsokGjort ||
            millis() - senasteForsok >= 3000) {
          klient.stop();
          samlar = false;
          radLangd = 0;
          if (!mdnsStartad) {
            mdnsStartad = MDNS.begin(egetHostnamn);
          }

          // Namnuppslagning vid varje nytt anslutningsforsok.
          serverIp = IPAddress(0, 0, 0, 0);
          if (mdnsStartad) {
            serverIp = MDNS.queryHost(String(nmeaHost), 1500);
          }

          if (serverIp == IPAddress(0, 0, 0, 0)) {
            nytt.natStatus = MDNS_FEL;
            loggHandelse("mDNS: RUT.local hittas inte.");
          } else {
            loggHandelse(
              "mDNS: RUT.local -> %s\n",
              serverIp.toString().c_str()
            );
            if (klient.connect(serverIp, nmeaPort, 1500)) {
              klient.setNoDelay(true);
              nytt.tcp = true;
              nytt.natStatus = 1;
              senasteByte = millis();
              loggHandelse("TCP ansluten till RUT.local:10110");
            } else {
              nytt.natStatus = -1;
              loggHandelse("TCP-anslutning misslyckades.");
            }
          }

          senasteForsok = millis();
          anslutningsForsokGjort = true;
        }
      }

      // TCP ar en strom: en NMEA-rad kan vara delad mellan flera lasningar.
      int budget = 512;
      while (budget-- > 0 && klient.available() > 0) {
        int inkommande = klient.read();
        if (inkommande < 0) break;
        senasteByte = millis();
        char c = (char)inkommande;

        if (c == '$') {
          radLangd = 0;
          rad[radLangd++] = c;
          samlar = true;
        } else if (samlar && (c == '\r' || c == '\n')) {
          rad[radLangd] = '\0';
          NmeaDecoded avkodad = {};

          if (decodeNmea(rad, avkodad)) {
            nytt.antalSatser++;
            if (avkodad.validMask || avkodad.invalidMask || avkodad.harStw || avkodad.harHdg) {
              nytt.antalRelevanta++;
            }

            if (avkodad.invalidMask & (1U << STW_INDEX)) nytt.harStw = false;
            if (avkodad.harStw) {
              nytt.harStw = true;
              nytt.stw = avkodad.stw;
              nytt.senastStw = millis();
            }
            if (avkodad.harHdg) {
              nytt.harHdg = true;
              nytt.hdg = avkodad.hdg;
              nytt.senastHdg = millis();
            }
            if (avkodad.validMask & (1U << VMG_INDEX)) {
              nytt.harDirektVmg = true;
              nytt.direktVmg = avkodad.values[VMG_INDEX];
              nytt.senastDirektVmg = millis();
            } else if (avkodad.invalidMask & (1U << VMG_INDEX)) nytt.harDirektVmg = false;
            for (int i = 0; i < ANTAL_INSTRUMENT; i++) {
              uint16_t bit = (uint16_t)(1U << i);
              if (avkodad.invalidMask & bit) {
                nytt.giltigt[i] = false;
              }
              if (avkodad.validMask & bit) {
                nytt.giltigt[i] = true;
                nytt.harData[i] = true;
                nytt.varde[i] = avkodad.values[i];
                if (i == 5) nytt.longitude = avkodad.longitude;
                if (i == 6) {
                  memcpy(nytt.utcDate, avkodad.utcDate, sizeof(nytt.utcDate));
                  memcpy(nytt.utcTime, avkodad.utcTime, sizeof(nytt.utcTime));
                }
                // NMEA saknar gemensam timestamp: anvand mottagningstid.
                nytt.senastNy[i] = millis();
              }
            }
          } else {
            nytt.felSatser++;
          }

          samlar = false;
          radLangd = 0;
        } else if (samlar) {
          if (c < 32 || c > 126 || radLangd >= sizeof(rad) - 1) {
            samlar = false;
            radLangd = 0;
            nytt.felSatser++;
          } else {
            rad[radLangd++] = c;
          }
        }
      }

      nytt.tcp = klient.connected();
      if (nytt.tcp) nytt.natStatus = 1;

      // Bryt en tyst anslutning efter 15 s for att kunna ateransluta.
      // Datalarmet aktiveras redan efter 5 s utan obligatoriska instrument.
      if (nytt.tcp && millis() - senasteByte >= 15000) {
        klient.stop();
        nytt.tcp = false;
        nytt.natStatus = -2;
        samlar = false;
        radLangd = 0;
        senasteForsok = millis();
        loggHandelse("TCP tyst i 15 s. Forsoker ateransluta.");
      }
    }

    uppdateraVmg(nytt, millis());

    // Publicera senaste lage regelbundet; skarmtimern ar separat.
    if (millis() - senastePublicering >= 50) {
      senastePublicering = millis();
      xQueueOverwrite(dataKo, &nytt);
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

// ---------- Larm och mute ----------

void uppdateraLarm() {
  if (klockLage.load()) return;
  bool nyttLarm = false;

  for (int i = 0; i < ANTAL_INSTRUMENT; i++) {
    if (
      kravsForLarm[i] &&
      dataAlder(i) >= LARMGRANS_MS
    ) {
      nyttLarm = true;
    }
  }

  if (nyttLarm != larmAktivt) {
    larmAktivt = nyttLarm;
    larmTystat = false;
    ljudFrame = 0;

    loggHandelse(
      larmAktivt
        ? "DATALARM: SOG eller COG saknar uppdateringar."
        : "Datalarm aterstallt."
    );
  }
}

void lasKnapp() {
  static bool senasteRa = HIGH;
  static bool stabil = HIGH;
  static bool langtryckGjort = false;
  static uint32_t andradTid = 0;
  static uint32_t nedtrycktTid = 0;
  bool ra = digitalRead(MUTE_KNAPP);
  if (ra != senasteRa) {
    senasteRa = ra;
    andradTid = millis();
  }
  if (millis() - andradTid >= 35 && ra != stabil) {
    stabil = ra;
    registreraAktivitet();
    if (stabil == LOW) {
      nedtrycktTid = millis();
      langtryckGjort = false;
    } else if (!langtryckGjort && !klockLage.load()) {
      if (larmAktivt) {
        larmTystat = true;
        loggHandelse("Larm tystat med BOOT.");
      }
      vaxlaVariant(1);
    }
  }
  if (stabil == LOW && !langtryckGjort && millis() - nedtrycktTid >= LAGESKNAPP_MS) {
    langtryckGjort = true;
    vaxlaLage();
  }
}

// ---------- Start av touch ----------

bool startaTouch() {
  Wire.begin(IIC_SDA, IIC_SCL);
  Wire.setClock(100000);
  delay(200);

#if defined(TP_RESET)
  pinMode(TP_RESET, OUTPUT);
  digitalWrite(TP_RESET, LOW);
  delay(30);
  digitalWrite(TP_RESET, HIGH);
  delay(200);
#elif defined(TP_RST)
  pinMode(TP_RST, OUTPUT);
  digitalWrite(TP_RST, LOW);
  delay(30);
  digitalWrite(TP_RST, HIGH);
  delay(200);
#endif

  for (int forsok = 1; forsok <= 5; forsok++) {
    loggHandelse(
      "Startar touch, forsok %d av 5...\n", forsok
    );

    if (touch->begin()) {
      loggHandelse("Touch startad.");
      return true;
    }

    delay(300);
  }

  loggHandelse("Touch svarar inte.");
  return false;
}

void lasTouch() {
  if (klockLage.load()) return;
  static uint32_t senasteLasning = 0;
  static uint32_t senasteByte = 0;
  static bool varNere = false;
  if (!touchFungerar || millis() - senasteLasning < 20) return;
  senasteLasning = millis();

  int fingrar = touch->IIC_Read_Device_Value(
    touch->Arduino_IIC_Touch::Value_Information::TOUCH_FINGER_NUMBER
  );
  bool nere = fingrar > 0 && fingrar <= 2;

  if (nere && !varNere && millis() - senasteByte > 300) {
    int x = touch->IIC_Read_Device_Value(
      touch->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_X
    );
    int y = touch->IIC_Read_Device_Value(
      touch->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_Y
    );
    if (x < 0 || x >= gfx->width() || y < 0 || y >= gfx->height()) {
      varNere = nere;
      return;
    }
    registreraAktivitet();
    senasteByte = millis();
    if (forstoratInstrument >= 0) {
      loggHandelse("Oversikt: stanger %s", aktivVariant == VARIANT_BATTERI ? batLabelRut[forstoratInstrument] : rubriker[forstoratInstrument]);
      forstoratInstrument = -1;
      sida = OVERSIKT_SIDA;
      sidaAndrad = true;
      varNere = nere;  // Samma fingertryck far inte oppna en ruta igen.
      return;
    }
    if (sida == OVERSIKT_SIDA && aktivVariant == VARIANT_AP) {
      int knapp = apTraff(x, y);
      if (knapp >= 0) {
        if (!apBusy.load()) {
          if (knapp == 0) apValjSlag = !apValjSlag;
          else {
            apBestall(apValjSlag ? (knapp == 1 ? 2 : 3) : (knapp == 1 ? 0 : 1));
            apValjSlag = false;
          }
        }
        varNere = nere;
        return;
      }
    }
    if (sida == OVERSIKT_SIDA && aktivVariant == VARIANT_APLAGE) {
      int knapp = apLageTraff(x, y);
      if (knapp >= 0) {
        if (!apBusy.load()) {
          if (knapp == 1) {                       // AUTO: tva tryck
            if (!apArmerad) apArmerad = true;
            else { apArmerad = false; apBestall(4); }
          } else {
            apArmerad = false;
            apBestall(knapp == 0 ? 5 : knapp == 2 ? 6 : 7);
          }
        }
        varNere = nere;
        return;
      }
      apArmerad = false;
    }
    if (sida == OVERSIKT_SIDA && aktivVariant < VARIANT_AP &&
        x >= GRID_VANSTER && x < GRID_VANSTER + GRID_BREDD &&
        y >= GRID_TOPP && y < GRID_TOPP + 3 * GRID_RADHOJD) {
      int kolumn = (x - GRID_VANSTER) / (GRID_BREDD / 2);
      int rad = (y - GRID_TOPP) / GRID_RADHOJD;
      forstoratInstrument = aktivVariant == VARIANT_BATTERI ? rad * 2 + kolumn : instrumentForRuta(rad * 2 + kolumn);
      sidaAndrad = true;
      loggHandelse("Forstorar %s", aktivVariant == VARIANT_BATTERI ? batLabelRut[forstoratInstrument] : rubriker[forstoratInstrument]);
      varNere = nere;
      return;
    }
    if (sida == STROM_SIDA && x >= 35 && x < gfx->width() - 35) {
      if (y >= 180 && y < 260) startaOm(false);
      else if (y >= 290 && y < 370) stangAv();
    }
    int riktning = 0;
    if (x >= 0 && x < gfx->width() && y >= pilHojd() - 40 &&
        y < pilHojd() + 40 && y < GRID_TOPP) {
      if (x < 90) riktning = -1;
      else if (x >= gfx->width() - 90) riktning = 1;
    }
    if (riktning != 0) {
      senasteByte = millis();
      navigeraSida(riktning);
      sidaAndrad = true;
      loggHandelse("Sida: %s | Touch: %d,%d",
        sidNamn[sida], x, y);
    }
  }
  varNere = nere;
}

// ---------- Start av ljud ----------

bool startaLjud() {
  pinMode(HOGTALARE_ENABLE, OUTPUT);
  digitalWrite(HOGTALARE_ENABLE, LOW);

  i2s.setPins(41, 45, 40, 42, 16);

  if (!i2s.begin(
    I2S_MODE_STD,
    LJUD_SAMPLE_RATE,
    I2S_DATA_BIT_WIDTH_16BIT,
    I2S_SLOT_MODE_STEREO,
    I2S_STD_SLOT_BOTH
  )) {
    loggHandelse("Kunde inte starta I2S.");
    return false;
  }

  ljudCodec = es8311_create(0, ES8311_ADDRRES_0);
  if (!ljudCodec) return false;

  es8311_clock_config_t klocka = {};
  klocka.mclk_inverted = false;
  klocka.sclk_inverted = false;
  klocka.mclk_from_mclk_pin = true;
  klocka.mclk_frequency = LJUD_SAMPLE_RATE * 256;
  klocka.sample_frequency = LJUD_SAMPLE_RATE;

  if (es8311_init(
    ljudCodec, &klocka,
    ES8311_RESOLUTION_16,
    ES8311_RESOLUTION_16
  ) != ESP_OK) return false;

  if (es8311_sample_frequency_config(
    ljudCodec,
    klocka.mclk_frequency,
    klocka.sample_frequency
  ) != ESP_OK) return false;

  if (es8311_microphone_config(
    ljudCodec, false
  ) != ESP_OK) return false;

  if (es8311_voice_volume_set(
    ljudCodec, LJUD_VOLYM, nullptr
  ) != ESP_OK) return false;

  digitalWrite(HOGTALARE_ENABLE, HIGH);
  loggHandelse("Ljud startat. Volym: 100.");
  return true;
}

void spelaLjud() {
  if (klockLage.load()) { delay(5); return; }
  if (!ljudOK) return;

  static int16_t buffer[160 * 2];

  static const int16_t sinus[16] = {
       0,  2296,  4243,  5543,
    6000,  5543,  4243,  2296,
       0, -2296, -4243, -5543,
   -6000, -5543, -4243, -2296
  };

  bool pipa = larmAktivt && !larmTystat;

  for (int i = 0; i < 160; i++) {
    int16_t sample = 0;

    if (pipa) {
      // 200 ms pip varannan sekund.
      uint32_t position = ljudFrame % 32000;

      if (position < 3200) {
        int32_t signal = sinus[ljudFrame % 16];

        if (position < 160) {
          signal = signal * (int32_t)position / 160;
        } else if (position >= 3040) {
          signal =
            signal * (int32_t)(3199 - position) / 160;
        }

        sample = (int16_t)signal;
      }

      ljudFrame++;
    } else {
      ljudFrame = 0;
    }

    buffer[i * 2] = sample;
    buffer[i * 2 + 1] = sample;
  }

  i2s.write(
    (const uint8_t*)buffer, sizeof(buffer)
  );
}

// ---------- Uppstart ----------

void setup() {
  // RTC GPIO0 maste aterga till vanlig GPIO efter deep sleep.
  rtc_gpio_deinit(GPIO_NUM_0);
  omstartRedanGjort = esp_reset_reason() == ESP_RST_SW &&
    omstartsMarkering == OMSTART_MARKOR;
  if (!omstartRedanGjort) omstartsMarkering = 0;
  USBSerial.begin(115200);
  pinMode(MUTE_KNAPP, INPUT_PULLUP);
  setenv("TZ", SVENSK_TIDSZON, 1);
  tzset();
  // ESP32:s systemklocka kan behallas vid mjukvaruomstart; kallstart
  // kraver en forsta tidsmottagning. Ingen falsk bygg-/kompileringstid anvands.
  harKlocktid = time(nullptr) >= (time_t)946684800;

#ifdef GFX_EXTRA_PRE_INIT
  GFX_EXTRA_PRE_INIT();
#endif

  if (!gfx->begin()) {
    loggHandelse(
      "Skarm/bildbuffert kunde inte startas. Kontrollera OPI PSRAM."
    );
    while (true) delay(1000);
  }

  gfx->fillScreen(FARG_BAKGRUND);
  textMitt("Startar...", 190, 3, FARG_ACCENT);
  gfx->flush();

  touchFungerar = startaTouch();
  panel->setBrightness(255);
  ljusKnappOK = startaLjusKnapp();
  if (!ljusKnappOK) loggHandelse("PWR ljusstyrka kunde inte startas");
  ljudOK = startaLjud();

  if (!ljudOK) {
    loggHandelse("Ljud kunde inte startas.");
  }

  loggHandelse("Prototyp 2.1: Race / Cuise / AP TCP DEBUG / Status");
  starttid = millis();
  bevakningSenastOK = starttid;
  senasteAktivitet = starttid;
  ritaSida();
  gfx->flush();

  dataKo = xQueueCreate(1, sizeof(Instrumentdata));
  apKo = xQueueCreate(1, sizeof(ApRequest));

  if (dataKo == nullptr || apKo == nullptr) {
    textMitt(
      "Minnesfel - starta om",
      380, 2, FARG_VARNING
    );
    gfx->flush();
    while (true) delay(1000);
  }

  if (xTaskCreate(
    natverksjobb,
    "NMEA_TCP",
    16384,
    nullptr,
    1,
    &natverksTask
  ) != pdPASS) {
    textMitt(
      "Minnesfel - starta om",
      380, 2, FARG_VARNING
    );
    gfx->flush();
    while (true) delay(1000);
  }
}

// ---------- Huvudloop ----------

void loop() {
  Instrumentdata inkommande;
  if (xQueueReceive(dataKo, &inkommande, 0) == pdTRUE &&
      !klockLage.load() && inkommande.session == natSession.load()) {
    senaste = inkommande;
    senasteSvar = millis();
    harSvar = true;
  }

  synkaKlocktid();
  uppdateraLarm();
  lasKnapp();
  lasLjusKnapp();
  lasTouch();
  {  // Hamta AP-status fran servern var 2:a sekund medan AP AV/PA-sidan visas.
    static uint32_t senasteApStatus = 0;
    if (!klockLage.load() && sida == OVERSIKT_SIDA && aktivVariant == VARIANT_APLAGE &&
        millis() - senasteApStatus >= 2000) {
      senasteApStatus = millis();
      apBestall(8);
    }
  }
  bevakaAnslutning();

  // Fast skarmtimer. Nya data, larm och touch aterstaller inte timern.
  static uint32_t senasteRitning = millis();
  uint32_t nu = millis();
  uint32_t forflutenTid = nu - senasteRitning;

  if (forflutenTid >= SKARMUPPDATERING_MS) {
    // Behall timerfasen och hoppa over missade bildrutor vid fordrojning.
    // Gor aldrig flera snabba omritningar for att hinna ikapp.
    senasteRitning +=
      (forflutenTid / SKARMUPPDATERING_MS) * SKARMUPPDATERING_MS;

    if (sidaAndrad) {
      sidaAndrad = false;
      ritaSida();
    } else {
      ritaVarde();
    }

    // Ett enda bildutskick per skarmtick.
    // Svarta raderingar och delvis ritad text syns aldrig pa panelen.
    gfx->flush();
  }

  spelaLjud();

  if (!ljudOK) delay(5);
}
