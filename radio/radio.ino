// ESP32-S3 N16R8 internet radio for an I2S DAC/amp (MAX98357A, PCM5102A)
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include "Audio.h"

Audio audio;
WebServer server(80);
DNSServer dns;
Preferences prefs;

// GPIOs that are safe on N16R8 (no flash, PSRAM, USB or strapping pins)
const int SAFE[] = {1,2,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,21,38,39,40,41,42,47,48};

const char DEFAULT_LIST[] =
  "SomaFM Groove Salad|http://ice1.somafm.com/groovesalad-128-mp3\n"
  "Radio Paradise|http://stream.radioparadise.com/mp3-192";

String ssid, pass, stations;
int pBclk, pLrc, pDout, pBtn, volume, current;
bool apMode = false, wantPlay = true;
unsigned long lastOk = 0, apStart = 0;

String esc(String s) {
  s.replace("&", "&amp;"); s.replace("<", "&lt;");
  s.replace(">", "&gt;");  s.replace("\"", "&quot;");
  return s;
}

int countStations() {
  int n = 0, from = 0;
  while (from < (int)stations.length()) {
    int end = stations.indexOf('\n', from);
    if (end < 0) end = stations.length();
    if (stations.substring(from, end).indexOf("http") >= 0) n++;
    from = end + 1;
  }
  return n;
}

bool getStation(int idx, String &name, String &url) {
  int n = 0, from = 0;
  while (from < (int)stations.length()) {
    int end = stations.indexOf('\n', from);
    if (end < 0) end = stations.length();
    String line = stations.substring(from, end);
    line.trim();
    from = end + 1;
    if (line.indexOf("http") < 0) continue;
    if (n++ != idx) continue;
    int bar = line.indexOf('|');
    name = bar < 0 ? line : line.substring(0, bar);
    url  = bar < 0 ? line : line.substring(bar + 1);
    url.trim();
    return true;
  }
  return false;
}

void play(int idx) {
  String name, url;
  if (!getStation(idx, name, url)) return;
  current = idx;
  wantPlay = true;
  prefs.putInt("current", current);
  audio.stopSong();
  audio.connecttohost(url.c_str());
  lastOk = millis();
}

String head() {
  return F("<!DOCTYPE html><meta charset=utf-8>"
    "<meta name=viewport content='width=device-width,initial-scale=1'>"
    "<style>body{font-family:sans-serif;max-width:480px;margin:auto;padding:16px;background:#111;color:#eee}"
    "input,select,textarea,button{width:100%;box-sizing:border-box;padding:10px;margin:4px 0;font-size:16px}"
    "a{color:#6cf}</style>");
}

void redirectHome() {
  server.sendHeader("Location", "/");
  server.send(303);
}

String pinSelect(const char *label, const char *key, int value, bool optional) {
  String h = String("<label>") + label + "<select name=" + key + ">";
  if (optional) h += "<option value=-1>Not used</option>";
  for (int p : SAFE) {
    h += "<option value=" + String(p) + (p == value ? " selected>" : ">") + "GPIO " + String(p) + "</option>";
  }
  return h + "</select></label>";
}

void setupPage() {
  String h = head() + "<h2>Radio setup</h2><form method=post action=/save>";
  h += "<label>WiFi name<input name=ssid list=nets required value=\"" + esc(ssid) + "\"></label><datalist id=nets>";
  int n = WiFi.scanNetworks();
  for (int i = 0; i < n; i++) h += "<option value=\"" + esc(WiFi.SSID(i)) + "\">";
  WiFi.scanDelete();
  h += "</datalist><label>Password<input type=password name=pass placeholder='Blank keeps saved one'></label>";
  h += pinSelect("I2S BCLK", "bclk", pBclk, false);
  h += pinSelect("I2S LRC / WS", "lrc", pLrc, false);
  h += pinSelect("I2S DOUT (to DIN)", "dout", pDout, false);
  h += pinSelect("Next station button (to GND)", "btn", pBtn, true);
  h += "<button>Save and restart</button></form>";
  server.send(200, "text/html", h);
}

void dashboard() {
  if (apMode) { setupPage(); return; }
  String name, url, h = head() + "<h2>ESP32 Radio</h2>";
  if (wantPlay && getStation(current, name, url)) {
    h += "<p>" + String(audio.isRunning() ? "Playing: " : "Connecting: ") + esc(name) + "</p>";
  } else h += "<p>Stopped</p>";

  for (int i = 0; getStation(i, name, url); i++) {
    h += "<form method=post action=/play><button name=i value=" + String(i) + ">" + esc(name) + "</button></form>";
  }
  h += "<form method=post action=/stop><button>Stop</button></form>";
  h += "<form method=post action=/volume><label>Volume<input type=range name=v min=0 max=21 value=" +
       String(volume) + " onchange=this.form.submit()></label></form>";
  h += "<h3>Stream links</h3><p>One per line: Name|URL</p><form method=post action=/stations>"
       "<textarea name=list rows=8 maxlength=3500>" + esc(stations) + "</textarea><button>Save list</button></form>";
  h += "<a href=/setup>WiFi and pin setup</a>";
  server.send(200, "text/html", h);
}

void save() {
  int b = server.arg("bclk").toInt(), l = server.arg("lrc").toInt();
  int d = server.arg("dout").toInt(), k = server.arg("btn").toInt();
  if (b == l || b == d || l == d || k == b || k == l || k == d) {
    server.send(400, "text/plain", "Each function needs a different pin. Go back and fix.");
    return;
  }
  String newSsid = server.arg("ssid"), newPass = server.arg("pass");
  if (newPass.length() || newSsid != ssid) prefs.putString("pass", newPass);
  prefs.putString("ssid", newSsid);
  prefs.putInt("bclk", b); prefs.putInt("lrc", l);
  prefs.putInt("dout", d); prefs.putInt("btn", k);
  server.send(200, "text/plain", "Saved. Restarting...");
  delay(1000);
  ESP.restart();
}

void startWeb() {
  server.on("/", HTTP_GET, dashboard);
  server.on("/setup", HTTP_GET, setupPage);
  server.on("/save", HTTP_POST, save);
  server.on("/play", HTTP_POST, []() { play(server.arg("i").toInt()); redirectHome(); });
  server.on("/stop", HTTP_POST, []() { wantPlay = false; audio.stopSong(); redirectHome(); });
  server.on("/volume", HTTP_POST, []() {
    volume = constrain((int)server.arg("v").toInt(), 0, 21);
    audio.setVolume(volume);
    prefs.putInt("volume", volume);
    redirectHome();
  });
  server.on("/stations", HTTP_POST, []() {
    stations = server.arg("list");
    stations.replace("\r", "");
    prefs.putString("stations", stations);
    current = 0;
    redirectHome();
  });
  server.onNotFound([]() {
    if (apMode) setupPage();
    else server.send(404, "text/plain", "Not found");
  });
  server.begin();
}

void checkButtons() {
  static bool lastBtn = HIGH;
  static unsigned long changed = 0, bootHeld = 0;

  if (pBtn >= 0 && millis() - changed > 200) {
    bool now = digitalRead(pBtn);
    if (now != lastBtn) {
      lastBtn = now;
      changed = millis();
      if (now == LOW && countStations() > 0) play((current + 1) % countStations());
    }
  }
  // Hold BOOT for 3 seconds to forget WiFi and open setup again
  if (digitalRead(0) == LOW) {
    if (!bootHeld) bootHeld = millis();
    if (millis() - bootHeld > 3000) { prefs.remove("ssid"); ESP.restart(); }
  } else bootHeld = 0;
}

void setup() {
  Serial.begin(115200);
  pinMode(0, INPUT_PULLUP);
  prefs.begin("radio", false);
  ssid     = prefs.getString("ssid", "");
  pass     = prefs.getString("pass", "");
  stations = prefs.getString("stations", DEFAULT_LIST);
  pBclk    = prefs.getInt("bclk", 5);
  pLrc     = prefs.getInt("lrc", 6);
  pDout    = prefs.getInt("dout", 4);
  pBtn     = prefs.getInt("btn", -1);
  volume   = prefs.getInt("volume", 12);
  current  = prefs.getInt("current", 0);
  if (pBtn >= 0) pinMode(pBtn, INPUT_PULLUP);

  WiFi.mode(WIFI_STA);
  if (ssid.length()) {
    WiFi.begin(ssid.c_str(), pass.c_str());
    unsigned long t = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t < 20000) delay(200);
  }

  audio.setPinout(pBclk, pLrc, pDout);
  audio.setVolume(volume);
  audio.setConnectionTimeout(3000, 5000);

  if (WiFi.status() == WL_CONNECTED) {
    WiFi.setSleep(false);  // prevents stream stutter
    WiFi.setAutoReconnect(true);
    MDNS.begin("esp-radio");
    startWeb();
    Serial.print("Dashboard: http://");
    Serial.println(WiFi.localIP());
    play(current);
  } else {
    apMode = true;
    apStart = millis();
    WiFi.mode(WIFI_AP_STA);
    WiFi.disconnect();
    WiFi.softAP("ESP-Radio-Setup", "radio1234");
    dns.start(53, "*", WiFi.softAPIP());
    startWeb();
  }
}

void loop() {
  server.handleClient();
  checkButtons();

  if (apMode) {
    dns.processNextRequest();
    // Retry saved WiFi after 3 minutes if nobody is using the setup page
    if (ssid.length() && WiFi.softAPgetStationNum() == 0 && millis() - apStart > 180000) ESP.restart();
  } else {
    audio.loop();
    if (audio.isRunning()) lastOk = millis();
    else if (wantPlay && WiFi.status() == WL_CONNECTED && millis() - lastOk > 8000) play(current);
  }
  vTaskDelay(1);
}
