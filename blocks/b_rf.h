// RF block (CC1101): record, playback, sweep.
// Bus arbitration 'C'. Data: /rf/captures/sig_NNNNN.txt (CAP v2).
// Layout contract: header y=0..16, rows y=20..60, hint bar y=63..75.
#pragma once
#include <SmartRC_CC1101.h>
#include "core.h"
#include "b_bus.h"
#include "b_gfx.h"
#include "b_sd.h"

#define RF_MHZ 433.92

// Capture buffer (shared: record fills it, playback parses into it).
#define RF_CAP_MAX_EDGES 512
#define RF_CAP_MAX_MS    200
#define RF_GDO0_TIMEOUT  5000

static uint8_t s_rfEdgeLevel[RF_CAP_MAX_EDGES];
static uint16_t s_rfEdgeDur[RF_CAP_MAX_EDGES];
static uint16_t s_rfEdgeCount = 0;

// File list (sorted by capture number).
#define RF_LIST_MAX 64
static int s_rfList[RF_LIST_MAX];

static int rfListCaptures() {
  int n = 0;
  File d = SD.open("/rf/captures");
  if (!d) return 0;
  File f;
  while ((f = d.openNextFile()) && n < RF_LIST_MAX) {
    const char* nm = f.name();
    const char* base = strrchr(nm, '/');
    base = base ? base + 1 : nm;
    int num = -1;
    if (sscanf(base, "sig_%d.txt", &num) == 1) s_rfList[n++] = num;
    f.close();
  }
  d.close();
  for (int i = 1; i < n; i++) {           // insertion sort by number
    int v = s_rfList[i], j = i - 1;
    while (j >= 0 && s_rfList[j] > v) { s_rfList[j + 1] = s_rfList[j]; j--; }
    s_rfList[j + 1] = v;
  }
  return n;
}

// ---- Record ----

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

  char path[48];
  int idx = rfListCaptures();
  snprintf(path, sizeof path, "/rf/captures/sig_%05d.txt", idx);
  File f = SD.open(path, FILE_WRITE);
  if (!f) { sdEndWork(); return; }

  f.println("# ONI CAP v2");
  f.printf("freq_mhz: %.2f\n", RF_MHZ);
  f.printf("rssi_dbm: %.1f\n", rssi);
  f.printf("time_ms: %lu\n", (unsigned long)millis());
  f.printf("edges: %u\n", s_rfEdgeCount);
  f.println("# idx,level,dur_us");
  for (uint16_t i = 0; i < s_rfEdgeCount; i++) {
    f.printf("%u,%u,%u\n", i, s_rfEdgeLevel[i], s_rfEdgeDur[i]);
  }
  f.close();
  sdEndWork();
  logf("[rf] saved %s rssi=%.1f edges=%u", path, rssi, s_rfEdgeCount);
}

#define RF_RSSI_MIN     -90.0
#define RF_RSSI_RELEASE -70.0
#define RF_SAVE_COOLDOWN 300
#define RF_SCAN_MS       100

static void rfRecord() {
  gfxHeader("RF RECORD");
  if (!ccReady()) { gfxRowAt(24, MAEL_RED, "CC1101 FAIL"); gfxHint("click=back"); return; }
  if (!busTake('C')) { gfxRowAt(24, MAEL_RED, "bus busy"); gfxHint("click=back"); return; }

  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setMHZ(RF_MHZ);
  ELECHOUSE_cc1101.setSyncMode(0);
  ELECHOUSE_cc1101.setPktFormat(3);
  ELECHOUSE_cc1101.SetRx();
  delay(20);

  int threshold = -60;
  gfxRowAt(20, MAEL_RED,   "THRESH: %d dBm", threshold);
  gfxRowAt(30, MAEL_TEXT,  "RSSI: --- dBm");
  gfxRowAt(40, MAEL_INDIGO, "SAVED: 0  MAX: ---");
  gfxRowAt(50, MAEL_RED,    "STOPPED");
  gfxHint("click=start/stop  long=exit");

  bool recording = false;
  float maxRssi = -200.0;
  bool aboveThresh = false;
  uint32_t lastSaveMs = 0;
  int savedCount = 0;
  uint32_t lastScan = 0;

  wfBeginBusy();
  while (wfBusy) {
    int d = enc.ticks();
    int ev = enc.poll();

    if (d) {
      threshold += d;
      if (threshold > -20) threshold = -20;
      if (threshold < -100) threshold = -100;
      gfxRowAt(20, MAEL_RED, "THRESH: %d dBm", threshold);
    }

    if (ev == 1) {
      recording = !recording;
      gfxRowAt(50, recording ? MAEL_INDIGO2 : MAEL_RED,
               recording ? "RECORDING" : "STOPPED");
    }
    if (ev == 2) break;

    if (millis() - lastScan >= RF_SCAN_MS) {
      lastScan = millis();
      float rssi = (float)ELECHOUSE_cc1101.getRssi();
      if (rssi > maxRssi) maxRssi = rssi;

      gfxRowAt(30, rssi > threshold ? MAEL_RED : MAEL_TEXT, "RSSI: %.1f dBm", rssi);
      gfxRowAt(40, MAEL_INDIGO, "SAVED: %d  MAX: %.1f", savedCount, maxRssi);

      bool saveNow = (recording && rssi > threshold && !aboveThresh &&
                      (millis() - lastSaveMs > RF_SAVE_COOLDOWN));
      if (saveNow) {
        rfCaptureGDO0();
        rfSaveToFile(rssi);
        savedCount++;
        lastSaveMs = millis();
        gfxRowAt(50, MAEL_INDIGO2, "SAVED #%d edges=%u", savedCount, s_rfEdgeCount);
      }

      if (rssi > threshold) aboveThresh = true;
      else if (rssi < RF_RSSI_RELEASE) aboveThresh = false;
    }
    delay(2);
  }

  ELECHOUSE_cc1101.SpiStrobe(0x39); // SIDLE
  wfEndBusy();
  busGive('C');

  gfxClearScreen();
  gfxHeader("RF RECORD");
  gfxRowAt(24, savedCount ? MAEL_INDIGO2 : MAEL_INDIGO, "saved: %d file(s)", savedCount);
  gfxRowAt(34, MAEL_INDIGO, "dir: /rf/captures");
  gfxHint("click=back");
}

// ---- Playback ----

// Parse sig_NNNNN.txt into the edge buffer. Returns edge count.
static int rfParseFile(int num) {
  char path[48];
  snprintf(path, sizeof path, "/rf/captures/sig_%05d.txt", num);
  if (!sdBeginWork()) return 0;
  File f = SD.open(path);
  if (!f) { sdEndWork(); return 0; }

  s_rfEdgeCount = 0;
  char b[48];
  bool inEdges = false;
  while (f.available() > 0 && s_rfEdgeCount < RF_CAP_MAX_EDGES) {
    int bi = 0, c;
    while ((c = f.read()) >= 0 && c != '\n' && bi < 46) b[bi++] = (char)c;
    b[bi] = 0;
    if (b[0] == '#') continue;
    if (!strncmp(b, "edges:", 6)) { inEdges = true; continue; }
    if (inEdges) {
      int idx, lvl, dur;
      if (sscanf(b, "%d,%d,%d", &idx, &lvl, &dur) == 3) {
        s_rfEdgeLevel[s_rfEdgeCount] = (uint8_t)lvl;
        s_rfEdgeDur[s_rfEdgeCount] = (uint16_t)dur;
        s_rfEdgeCount++;
      }
    }
  }
  f.close();
  sdEndWork();
  logf("[rf] parsed %s edges=%u", path, s_rfEdgeCount);
  return s_rfEdgeCount;
}

// Async OOK TX: drive GDO0 directly, radio modulator follows the level.
static void rfPlayEdges() {
  pinMode(CC1101_GDO0, OUTPUT);
  uint32_t totalUs = 0;
  for (uint16_t i = 0; i < s_rfEdgeCount; i++) totalUs += s_rfEdgeDur[i];

  for (uint16_t i = 0; i < s_rfEdgeCount; i++) {
    digitalWrite(CC1101_GDO0, s_rfEdgeLevel[i] ? HIGH : LOW);
    delayMicroseconds(s_rfEdgeDur[i]);
    if ((i & 15) == 0) {
      gfxRowAt(40, MAEL_INDIGO2, "play %d/%d", i, (int)s_rfEdgeCount);
      if (enc.poll() == 2) break;   // long press = stop
      enc.ticks();
    }
  }
  pinMode(CC1101_GDO0, INPUT);
  logf("[rf] played edges=%u total_ms=%lu", s_rfEdgeCount, (unsigned long)(totalUs / 1000));
}

static void rfPlayback() {
  gfxHeader("RF PLAY");
  if (!ccReady()) { gfxRowAt(24, MAEL_RED, "CC1101 FAIL"); gfxHint("click=back"); return; }

  int n;
  busGive('C'); // make sure 'C' is free for the SD phase below
  if (sdBeginWork()) { n = rfListCaptures(); sdEndWork(); }
  else n = 0;

  if (n == 0) {
    gfxRowAt(24, MAEL_INDIGO, "no captures");
    gfxRowAt(34, MAEL_INDIGO, "record one first");
    gfxHint("click=back");
    return;
  }

  int sel = n - 1; // newest by default
  int shown = -1;
  bool playing = false;

  for (;;) {
    int d = enc.ticks();
    int ev = enc.poll();

    if (d && !playing) {
      sel = ((sel + d) % n + n) % n;
      shown = -1;
    }
    if (ev == 2) break; // long = exit

    if (shown != sel) {
      shown = sel;
      gfxRowAt(20, MAEL_RED, "FILE sig_%05d", s_rfList[sel]);
      gfxRowAt(30, MAEL_INDIGO, "%d/%d  click=play", sel + 1, n);
      gfxRowAt(40, MAEL_INDIGO, "                ");
      gfxRowAt(50, MAEL_INDIGO, "                ");
    }
    if (ev == 1 && !playing) {
      playing = true;
      gfxHint("playing...  long=stop");
      // SD phase first: parse the file without holding 'C'.
      int edges = rfParseFile(s_rfList[sel]);
      if (edges == 0) {
        gfxRowAt(50, MAEL_RED, "parse FAIL");
        playing = false;
        gfxHint("click=play");
        continue;
      }
      if (!busTake('C')) {
        gfxRowAt(50, MAEL_RED, "bus busy");
        playing = false;
        gfxHint("click=play");
        continue;
      }
      ELECHOUSE_cc1101.setModulation(2);
      ELECHOUSE_cc1101.setMHZ(RF_MHZ);
      ELECHOUSE_cc1101.setSyncMode(0);
      ELECHOUSE_cc1101.setPktFormat(3);
      ELECHOUSE_cc1101.SetTx();
      delay(5);
      rfPlayEdges();
      ELECHOUSE_cc1101.SpiStrobe(0x39); // SIDLE
      busGive('C');
      playing = false;
      gfxRowAt(40, MAEL_INDIGO2, "done edges=%u", s_rfEdgeCount);
      gfxRowAt(50, MAEL_INDIGO, "click=play  long=exit");
    }
    delay(2);
  }

  ELECHOUSE_cc1101.SpiStrobe(0x39); // SIDLE
  gfxHint("click=back");
}

static void rfSweep() {
  gfxHeader("RF SWEEP");
  if (!ccReady()) { gfxRowAt(24, MAEL_RED, "CC1101 FAIL"); gfxHint("click=back"); return; }
  if (!busTake('C')) { gfxRowAt(24, MAEL_RED, "bus busy"); gfxHint("click=back"); return; }
  gfxHint("ch0-8 433.92  long=stop");
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setMHZ(RF_MHZ);
  wfBeginBusy();
  uint8_t pat[8] = { 0xAA, 0xAA, 0xAA, 0x2D, 0xD5, 0x55, 0x55, 0x2D };
  for (int ch = 0; ch <= 8 && wfBusy && !wfStopRequested(); ch++) {
    ELECHOUSE_cc1101.setChannel(ch);
    ELECHOUSE_cc1101.SetTx();
    for (int k = 0; k < 4; k++) ELECHOUSE_cc1101.SendData(pat, 8, 5);
    ELECHOUSE_cc1101.SpiStrobe(0x39);
    gfxRowAt(30, MAEL_INDIGO2, "ch=%d tx4", ch);
    delay(50);
  }
  wfEndBusy();
  busGive('C');
  gfxRowAt(44, MAEL_INDIGO, "done");
}