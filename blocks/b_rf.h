// Блок RF (CC1101): запись сигнала, воспроизведение, перебор популярных сигналов.
// Арбитр шины 'C'. Данные: /rf/captures/cap_NNN.pcap-like (.raw: freq,rate,bytes).
// Формат .raw: [4]=freq_hz [2]=bitrate_raw [2]=len [N]=payload — свой простой формат,
// полный raw-IFS сэмпл (для точного повтора) — этап 2 (нужен radio raw RX).
#pragma once
#include <SmartRC_CC1101.h>
#include "core.h"
#include "b_bus.h"
#include "b_gfx.h"
#include "b_sd.h"

#define RF_MHZ 433.92

// Последний принятый пакет в RAM (для воспроизведения; SD-загрузка — след. ревизия)
static uint8_t s_rfLast[64] = {0};
static int s_rfLastLen = 0;

static int rfCapCount() {
  int n = 0;
  File d = SD.open("/rf/captures");
  if (!d) return 0;
  File f;
  while ((f = d.openNextFile())) { n++; f.close(); }
  d.close();
  return n;
}

// ---------- 1. Запись сигнала: RSSI-монитор + захват GDO0 (асинхронный OOK) ----------
// Порог записи выбирается энкодером (клик — старт/старт-стоп, long — выход в меню).
#define RF_RSSI_MIN      -90.0
#define RF_RSSI_RELEASE  -70.0
#define RF_SAVE_COOLDOWN 300
#define RF_SCAN_MS       100
#define RF_CAP_MAX_EDGES 512
#define RF_CAP_MAX_MS    200
#define RF_GDO0_TIMEOUT  5000

static uint8_t s_rfEdgeLevel[RF_CAP_MAX_EDGES];
static uint16_t s_rfEdgeDur[RF_CAP_MAX_EDGES];
static uint16_t s_rfEdgeCount = 0;

static void rfCaptureGDO0() {
  s_rfEdgeCount = 0;
  uint32_t start = millis();
  uint32_t lastEdgeUs = micros();
  uint8_t lastLevel = digitalRead(CC1101_GDO0);

  while (millis() - start < RF_CAP_MAX_MS) {
    uint8_t lvl = digitalRead(CC1101_GDO0);
    if (lvl != lastLevel) {
      uint32_t now = micros();
      uint32_t dur = now - lastEdgeUs;
      if (s_rfEdgeCount < RF_CAP_MAX_EDGES) {
        s_rfEdgeLevel[s_rfEdgeCount] = lvl;
        s_rfEdgeDur[s_rfEdgeCount] = (dur > 65535) ? 65535 : (uint16_t)dur;
        s_rfEdgeCount++;
      }
      lastEdgeUs = now;
      lastLevel = lvl;
    }
    if (s_rfEdgeCount > 0 && (micros() - lastEdgeUs) > RF_GDO0_TIMEOUT) break;
  }
  logf("[rf] CAPTURE edges=%u", s_rfEdgeCount);
}

static void rfSaveToFile(float rssi) {
  if (!sdReady()) return;
  if (!sdBeginWork()) return;

  char path[64];
  int idx = rfCapCount();
  snprintf(path, sizeof path, "/rf/captures/sig_%05d.txt", idx);
  File f = SD.open(path, FILE_WRITE);
  if (!f) { sdEndWork(); return; }

  f.println("=== CC1101 SIGNAL (async serial) ===");
  f.printf("time_ms: %lu\n", (unsigned long)millis());
  f.printf("rssi_dbm: %.1f\n", rssi);
  f.printf("edges: %u\n", s_rfEdgeCount);
  f.println("idx,level,dur_us");
  for (uint16_t i = 0; i < s_rfEdgeCount; i++) {
    f.printf("%u,%u,%u\n", i, s_rfEdgeLevel[i], s_rfEdgeDur[i]);
  }
  f.close();
  sdEndWork();
  logf("[rf] saved %s rssi=%.1f edges=%u", path, rssi, s_rfEdgeCount);
}

static void rfRecord() {
  gfxHeader("RF RECORD");
  if (!ccReady()) { gfxNote("CC1101 FAIL"); return; }
  if (!busTake('C')) { gfxNote("bus busy"); return; }

  // Настройка: асинхронный OOK, 433.92 МГц
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setMHZ(RF_MHZ);
  ELECHOUSE_cc1101.setSyncMode(0);
  ELECHOUSE_cc1101.setPktFormat(3);
  ELECHOUSE_cc1101.SetRx();
  delay(20);

  gfxRowAt(20, TFT_CYAN, "THRESH: -60 dBm");
  gfxRowAt(50, TFT_RED, "STOPPED");
  gfxNote("click=start  long=exit");

  int threshold = -60;  // порог dBm
  bool recording = false;  // флаг записи
  float lastRssi = -200.0, maxRssi = -200.0;
  bool aboveThresh = false;
  uint32_t lastSaveMs = 0;
  int savedCount = 0;
  uint32_t lastScan = 0;

  wfBeginBusy();
  while (wfBusy) {
    int d = enc.ticks();
    int ev = enc.poll();

    // Энкодер: выбор порога
    if (d) {
      threshold += d;
      if (threshold > -20) threshold = -20;
      if (threshold < -100) threshold = -100;
      gfxRowAt(20, TFT_CYAN, "THRESH: %d dBm", threshold);
    }

    // Клик: start/stop записи
    if (ev == 1) {
      recording = !recording;
      gfxRowAt(50, recording ? TFT_GREEN : TFT_RED, recording ? "RECORDING" : "STOPPED");
    }

    // Long press: немедленный стоп + выход
    if (ev == 2) break;

    // Опрос RSSI каждые RF_SCAN_MS
    if (millis() - lastScan >= RF_SCAN_MS) {
      lastScan = millis();
      float rssi = ELECHOUSE_cc1101.getRssi();
      lastRssi = rssi;
      if (rssi > maxRssi) maxRssi = rssi;

      gfxRowAt(30, rssi > threshold ? TFT_RED : TFT_WHITE, "RSSI: %.1f dBm", rssi);
      gfxRowAt(40, TFT_SILVER, "SAVED: %d  MAX: %.1f", savedCount, maxRssi);

      // Запись при превышении порога (только если recording=true)
      bool saveNow = (recording && rssi > threshold && !aboveThresh &&
                      (millis() - lastSaveMs > RF_SAVE_COOLDOWN));
      if (saveNow) {
        rfCaptureGDO0();
        rfSaveToFile(rssi);
        savedCount++;
        lastSaveMs = millis();
        gfxRowAt(50, TFT_GREEN, "SAVED #%d edges=%u", savedCount, s_rfEdgeCount);
      }

      if (rssi > threshold) aboveThresh = true;
      else if (rssi < RF_RSSI_RELEASE) aboveThresh = false;
    }
    delay(2);
  }

  ELECHOUSE_cc1101.SpiStrobe(0x39);  // SIDLE
  wfEndBusy();
  busGive('C');
  gfxNote("EXIT: files on /rf/captures");
}

// ---------- 2. Воспроизведение: RAM-буфер (последняя запись) или SD-файл ----------
static int rfLoadFile(int idx) { // загрузить cap_NNN.raw в s_rfLast; 0 = нет файла
  char path[64];
  snprintf(path, sizeof path, "/rf/captures/cap_%03d.raw", idx);
  if (!sdBeginWork()) return 0;
  File f = SD.open(path, FILE_READ);
  int n = 0;
  if (f) {
    uint8_t hdr[8];
    if (f.readBytes((char*)hdr, 8) == 8) {
      uint16_t ln;
      memcpy(&ln, hdr + 4, 2);
      if (ln > 0 && ln <= 64) n = f.read(s_rfLast, ln);
    }
    f.close();
  }
  sdEndWork();
  if (n > 0) s_rfLastLen = n;
  return n;
}

static void rfPlayback() {
  gfxHeader("RF PLAYBACK");
  if (!ccReady()) { gfxNote("CC1101 FAIL"); return; }
  if (!busTake('C')) { gfxNote("bus busy"); return; }
  if (s_rfLastLen == 0) {
    // SD-доступ при держимой шине 'C' невозможен (арбитр запрещает вложенное
    // владение): отпускаем 'C', считаем/грузим, берём обратно.
    int c = 0;
    busGive('C');
    if (sdReady() && sdBeginWork()) { c = rfCapCount(); sdEndWork(); }
    gfxNote(c > 0 ? "loading last cap" : "no cap in RAM/SD");
    if (c > 0) {
      int n = 0;
      for (int i = c - 1; i >= 0 && n == 0; i--) n = rfLoadFile(i);
      if (!busTake('C')) { gfxNote("bus lost"); return; }
      if (n == 0) { busGive('C'); return; }
    } else if (!busTake('C')) { gfxNote("bus lost"); return; }
  }
  if (s_rfLastLen == 0) { gfxNote("nothing to play"); busGive('C'); return; }
  gfxNote("long=stop after burst");
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setMHZ(RF_MHZ);
  ELECHOUSE_cc1101.SetTx();
  int reps = 0;
  for (int k = 0; k < 8; k++) {
    ELECHOUSE_cc1101.SendData(s_rfLast, s_rfLastLen, 10);
    reps++;
    gfxStatus("sent %d/%d len=%d", reps, 8, s_rfLastLen);
    if (wfStopRequested()) break;
  }
  ELECHOUSE_cc1101.SpiStrobe(0x39);
  busGive('C');
}

// ---------- 3. Перебор популярных сигналов ----------
// Заглушка-каркас: честный перебор берётся из списка (реестр кодов шлагбаумов
// с GitHub — отдельный этап, файл /rf/codes.bin на SD). Пока: проба каналов 0..8
// 2-FSK 433.92 короткими преамбулами (проверка TRX-тракта, не «взлом шлагбаума»).
static void rfSweep() {
  gfxHeader("RF SWEEP");
  if (!ccReady()) { gfxNote("CC1101 FAIL"); return; }
  if (!busTake('C')) { gfxNote("bus busy"); return; }
  gfxNote("ch0-8 433.92 long=stop");
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setMHZ(RF_MHZ);
  wfBeginBusy();
  uint8_t pat[8] = { 0xAA, 0xAA, 0xAA, 0x2D, 0xD5, 0x55, 0x55, 0x2D };
  for (int ch = 0; ch <= 8 && wfBusy && !wfStopRequested(); ch++) {
    ELECHOUSE_cc1101.setChannel(ch);
    ELECHOUSE_cc1101.SetTx();
    for (int k = 0; k < 4; k++) ELECHOUSE_cc1101.SendData(pat, 8, 5);
    ELECHOUSE_cc1101.SpiStrobe(0x39);
    gfxStatus("ch=%d tx4", ch);
    delay(50);
  }
  wfEndBusy();
  busGive('C');
  gfxNote("real codes: /rf/codes.bin (TODO)");
}
