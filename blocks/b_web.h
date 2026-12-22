// WEB block: file server for downloading data from SD card.
// AP mode ONI-web, HTTP server, file browser, download.
// Dependencies: b_sd.h (SD), b_gfx.h (display), b_wifi.h (wfStopRequested), b_settings.h (s_webPass).
#pragma once
#include <WiFi.h>
#include <WebServer.h>
#include "core.h"
#include "b_sd.h"
#include "b_gfx.h"
#include "b_encoder.h"
#include "b_wifi.h"
#include "b_settings.h"

static WebServer* webSrv = nullptr;
static bool webBusy = false;

static void webStop() {
  if (webSrv) {
    webSrv->close();
    delete webSrv;
    webSrv = nullptr;
  }
  WiFi.softAPdisconnect(true);
  logf("[web] stopped");
}

// Home page: folder list
static void webIndex() {
  if (!sdReady()) {
    webSrv->send(500, "text/html", "<h1>SD FAIL</h1>");
    return;
  }
  if (!sdBeginWork()) {
    webSrv->send(500, "text/html", "<h1>SD MOUNT FAIL</h1>");
    return;
  }
  
  String html = "<!DOCTYPE html><html><head><meta charset=utf-8>"
                "<meta name=viewport content='width=device-width,initial-scale=1'>"
                "<title>ONI Files</title>"
                "<style>body{font-family:sans-serif;padding:16px;max-width:600px;margin:0 auto;"
                "background:#06030c;color:#e8e0e0}"
                "h1{color:#ff1a1a}.mael{color:#ff1a1a;letter-spacing:2px}"
                "a{display:block;padding:12px;margin:8px 0;background:#14142e;color:#e8e0e0;"
                "text-decoration:none;border-radius:4px;border:1px solid #6a5aff}"
                "a:hover{background:#6a5aff;color:#06030c}"
                ".folder{border-color:#ff1a1a;color:#ff1a1a}.folder:hover{background:#ff1a1a;color:#06030c}"
                ".size{float:right;color:#8888ff;font-size:0.9em}"
                "</style></head><body>"
                "<div class='mael'>&#9619;&#9618;&#9617; MAELSTROM &#9617;&#9618;&#9619;</div>"
                "<h1>ONI SD Card</h1>";
  
  // Root folders
  File root = SD.open("/");
  if (root) {
    while (File entry = root.openNextFile()) {
      if (entry.isDirectory()) {
        String name = entry.name();
        html += "<a href='?dir=" + name + "' class='folder'>&#128193; " + name + "</a>";
      }
      entry.close();
    }
    root.close();
  }
  
  html += "</body></html>";
  sdEndWork();
  webSrv->send(200, "text/html", html);
}

// File list in folder
static void webListDir() {
  String dir = webSrv->arg("dir");
  if (dir.length() == 0) {
    webIndex();
    return;
  }
  
  if (!sdBeginWork()) {
    webSrv->send(500, "text/html", "<h1>SD MOUNT FAIL</h1>");
    return;
  }
  
  String path = "/" + dir;
  File d = SD.open(path.c_str());
  if (!d || !d.isDirectory()) {
    sdEndWork();
    webSrv->send(404, "text/html", "<h1>Dir not found</h1>");
    return;
  }
  
  String html = "<!DOCTYPE html><html><head><meta charset=utf-8>"
                "<meta name=viewport content='width=device-width,initial-scale=1'>"
                "<title>ONI Files: " + dir + "</title>"
                "<style>body{font-family:sans-serif;padding:16px;max-width:600px;margin:0 auto;"
                "background:#06030c;color:#e8e0e0}"
                "h1{color:#ff1a1a}.mael{color:#ff1a1a;letter-spacing:2px}"
                "a{display:block;padding:12px;margin:8px 0;background:#14142e;color:#e8e0e0;"
                "text-decoration:none;border-radius:4px;border:1px solid #6a5aff}"
                "a:hover{background:#6a5aff;color:#06030c}"
                ".back{border-color:#8888ff}"
                ".size{float:right;color:#8888ff;font-size:0.9em}"
                "</style></head><body>"
                "<div class='mael'>&#9619;&#9618;&#9617; MAELSTROM &#9617;&#9618;&#9619;</div>"
                "<h1>&#128193; " + dir + "</h1>"
                "<a href='/' class='back'>&#11013; Back to root</a>";
  
  while (File entry = d.openNextFile()) {
    if (!entry.isDirectory()) {
      String name = entry.name();
      size_t sz = entry.size();
      String szStr;
      if (sz < 1024) szStr = String(sz) + " B";
      else if (sz < 1024*1024) szStr = String(sz/1024) + " KB";
      else szStr = String(sz/(1024*1024)) + " MB";
      
      html += "<a href='/download?file=" + dir + "/" + name + "'>"
              "&#128196; " + name + " <span class='size'>" + szStr + "</span></a>";
    }
    entry.close();
  }
  
  d.close();
  sdEndWork();
  html += "</body></html>";
  webSrv->send(200, "text/html", html);
}

// File download
static void webDownload() {
  String file = webSrv->arg("file");
  if (file.length() == 0) {
    webSrv->send(400, "text/plain", "No file specified");
    return;
  }
  
  if (!sdBeginWork()) {
    webSrv->send(500, "text/plain", "SD mount fail");
    return;
  }
  
  String path = "/" + file;
  File f = SD.open(path.c_str(), FILE_READ);
  if (!f) {
    sdEndWork();
    webSrv->send(404, "text/plain", "File not found");
    return;
  }
  
  // Content-Disposition: attachment for download
  String filename = path;
  int slash = filename.lastIndexOf('/');
  if (slash >= 0) filename = filename.substring(slash + 1);
  
  webSrv->sendHeader("Content-Disposition", "attachment; filename=\"" + filename + "\"");
  webSrv->streamFile(f, "application/octet-stream");
  f.close();
  sdEndWork();
}

// Main menu function: start WEB + wait
static void webMode() {
  gfxHeader("WEB MODE");
  
  if (!sdReady()) {
    gfxNote("SD FAIL");
    return;
  }
  
  // AP mode with password from settings
  WiFi.softAP("ONI-web", s_webPass, 1, 0, 8);
  IPAddress ip = WiFi.softAPIP();
  logf("[web] AP started, IP=%s pass='%s'", ip.toString().c_str(), s_webPass);
  
  webSrv = new WebServer(80);
  webSrv->on("/", webIndex);
  webSrv->on("/download", webDownload);
  webSrv->onNotFound(webListDir);
  webSrv->begin();
  
  webBusy = true;
  gfxRow(true, "AP: ONI-web");
  gfxRow(true, "IP: %s", ip.toString().c_str());
  gfxRow(true, "pass: %s", s_webPass);
  gfxNote("long=stop");
  
  while (webBusy && !wfStopRequested()) {
    webSrv->handleClient();
    delay(5);
  }
  
  webStop();
  gfxNote("STOP: web off");
}