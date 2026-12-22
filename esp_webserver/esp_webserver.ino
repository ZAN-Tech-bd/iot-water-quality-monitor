#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <DNSServer.h>
#include <EEPROM.h>
#include <SoftwareSerial.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "pages.h"

// Ei hotspot sob somoy chalu thake
const char* AP_SSID = "WaterMonitor";
const char* AP_PASS = "12345678";

// Optional default WiFi. Khali rakhun: hotspot er /wifi page theke set korun.
// Nijer password likhe kokhono GitHub e push korben na.
const char* DEFAULT_SSID = "";
const char* DEFAULT_PASS = "";

struct Settings {
  uint32_t magic;
  char ssid[33];
  char pass[64];
  float clearV, phRef, phRefV, phSlope, tdsFactor, tempOffset;
} cfg;
const uint32_t MAGIC = 0x57415431;

SoftwareSerial uno;           // Uno pin 3 -> divider -> D7
ESP8266WebServer server(80);
DNSServer dns;
LiquidCrystal_I2C* lcd = nullptr;   // SDA = D2, SCL = D1

// Uno theke asha kacha man
float rawTemp = NAN, turbV = NAN, rawTds = NAN, phV = NAN;
unsigned long lastData = 0;

bool connecting = false, pending = false, forgetPending = false;
char newSsid[33], newPass[64];
String wifiNote;
unsigned long connectStart = 0, lostSince = 0, lastRetry = 0, actionAt = 0;

// ---------- settings ----------
void defaultCalibration() {
  cfg.clearV = 3.52;
  cfg.phRef = 7.00;
  cfg.phRefV = 2.495;
  cfg.phSlope = 0.18;
  cfg.tdsFactor = 1.0;
  cfg.tempOffset = 0.0;
}

void saveSettings() {
  EEPROM.put(0, cfg);
  EEPROM.commit();
}

void loadSettings() {
  EEPROM.begin(sizeof(Settings));
  EEPROM.get(0, cfg);
  if (cfg.magic != MAGIC) {
    memset(&cfg, 0, sizeof(cfg));
    cfg.magic = MAGIC;
    strlcpy(cfg.ssid, DEFAULT_SSID, sizeof(cfg.ssid));
    strlcpy(cfg.pass, DEFAULT_PASS, sizeof(cfg.pass));
    defaultCalibration();
    saveSettings();
  }
}

// ---------- Uno data ----------
float numberAfter(const String& s, const char* label) {
  int i = s.indexOf(label);
  if (i < 0) return NAN;
  const char* p = s.c_str() + i + strlen(label);
  char* end;
  float v = strtod(p, &end);
  return end == p ? NAN : v;
}

void readUno() {
  static String line;
  while (uno.available()) {
    char c = uno.read();
    if (c == '\n') {
      line.trim();
      int ph = line.indexOf("pH:");
      int open = ph < 0 ? -1 : line.indexOf('(', ph);
      if (line.startsWith("Temp:") && open > 0 && line.endsWith("V)")) {   // shudhu pura line
        rawTemp = numberAfter(line, "Temp: ");
        turbV = numberAfter(line, "Turbidity: ");
        rawTds = numberAfter(line, "TDS: ");
        phV = strtod(line.c_str() + open + 1, nullptr);
        lastData = millis();
        Serial.println(line);
      }
      line = "";
    } else if (line.length() < 160) {
      line += c;
    }
  }
}

bool fresh() { return lastData && millis() - lastData < 10000; }
float phNow()  { return cfg.phRef + (cfg.phRefV - phV) / cfg.phSlope; }
float tdsNow() { return rawTds * cfg.tdsFactor; }

// 0 Clear, 1 Cloudy, 2 Dirty, 3 Check sensor, -1 no data
int turbState() {
  if (!fresh() || isnan(turbV)) return -1;
  float percent = turbV / cfg.clearV * 100.0;
  return turbV < 0.2 ? 3 : percent >= 90 ? 0 : percent >= 60 ? 1 : 2;
}

// ---------- web ----------
String num(float v, int digits) {
  if (!fresh() || isnan(v)) return "null";
  return String(v, digits);
}

String jsonText(const String& s) {
  String out = "\"";
  for (unsigned i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if ((uint8_t)c >= 32) out += c;
  }
  return out + "\"";
}

String netText() {
  String t;
  if (WiFi.status() == WL_CONNECTED)
    t = "WiFi: " + WiFi.SSID() + " (" + WiFi.localIP().toString() + ")";
  else if (connecting)
    t = "Connecting to WiFi...";
  else
    t = "No WiFi";
  return t + " | Hotspot: " + AP_SSID + " (192.168.4.1)";
}

void handleData() {
  int state = turbState();
  String j = "{\"fresh\":";
  j += fresh() ? "true" : "false";
  j += lcd ? ",\"lcd\":true" : ",\"lcd\":false";
  j += ",\"temp\":" + num(rawTemp + cfg.tempOffset, 1);
  j += ",\"turbV\":" + num(turbV, 2);
  j += ",\"turbStatus\":" + (state < 0 ? String("null") : String(state));
  j += ",\"turbPct\":" + num(turbV / cfg.clearV * 100.0, 0);
  j += ",\"tds\":" + num(tdsNow(), 0);
  j += ",\"ph\":" + num(phNow(), 2) + ",\"phV\":" + num(phV, 2);
  j += ",\"cal\":{\"clearV\":" + String(cfg.clearV, 3) + ",\"phRef\":" + String(cfg.phRef, 2);
  j += ",\"phRefV\":" + String(cfg.phRefV, 3) + ",\"slope\":" + String(cfg.phSlope, 4);
  j += ",\"tds\":" + String(cfg.tdsFactor, 3) + ",\"tempOff\":" + String(cfg.tempOffset, 2) + "}";
  j += ",\"net\":" + jsonText(netText()) + "}";
  server.send(200, "application/json", j);
}

void reply(int code, const char* text) {
  server.send(code, "text/plain; charset=utf-8", text);
}

void handleCal() {
  String type = server.arg("type");
  float value = server.arg("value").toFloat();

  if (type == "reset") {
    defaultCalibration();
  } else {
    if (!fresh()) return reply(409, "Not saved: no data from the Uno");
    if (type == "turb") {
      if (turbV < 1.0) return reply(400, "Voltage too low, check the sensor");
      cfg.clearV = turbV;
    } else if (type == "ph1") {
      if (value < 0.5 || value > 13.5 || phV < 0.3 || phV > 4.7) return reply(400, "Value or sensor reading is not valid");
      cfg.phRef = value;
      cfg.phRefV = phV;
    } else if (type == "ph2") {
      if (value < 0.5 || value > 13.5 || fabs(value - cfg.phRef) < 1.0)
        return reply(400, "The second pH must differ from the first by at least 1");
      float slope = (phV - cfg.phRefV) / (cfg.phRef - value);
      if (slope < 0.05 || slope > 0.35) return reply(400, "Not saved: voltage difference looks wrong");
      cfg.phSlope = slope;
    } else if (type == "tds") {
      if (isnan(rawTds) || rawTds < 10 || value < 1 || value > 5000) return reply(400, "Value or sensor reading is not valid");
      float factor = value / rawTds;
      if (factor < 0.3 || factor > 3.0) return reply(400, "Not saved: difference is too large");
      cfg.tdsFactor = factor;
    } else if (type == "temp") {
      if (isnan(rawTemp) || fabs(value - rawTemp) > 10) return reply(400, "Value or sensor reading is not valid");
      cfg.tempOffset = value - rawTemp;
    } else {
      return reply(400, "Unknown option");
    }
  }
  saveSettings();
  reply(200, "Saved");
}

void handleScan() {
  int n = WiFi.scanComplete();
  if (server.hasArg("start") && n != WIFI_SCAN_RUNNING) {
    WiFi.scanDelete();
    WiFi.scanNetworks(true);
    n = WIFI_SCAN_RUNNING;
  }
  if (n < 0) return server.send(200, "application/json", "{\"running\":true,\"nets\":[]}");
  String j = "{\"running\":false,\"nets\":[";
  bool first = true;
  for (int i = 0; i < n && i < 20; i++) {
    if (WiFi.SSID(i).length() == 0) continue;
    if (!first) j += ',';
    first = false;
    j += "{\"ssid\":" + jsonText(WiFi.SSID(i)) + ",\"rssi\":" + String(WiFi.RSSI(i));
    j += ",\"lock\":";
    j += WiFi.encryptionType(i) == ENC_TYPE_NONE ? "false}" : "true}";
  }
  server.send(200, "application/json", j + "]}");
}

void handleStatus() {
  String t = netText();
  if (wifiNote.length()) t += " - " + wifiNote;
  server.send(200, "application/json", "{\"text\":" + jsonText(t) + "}");
}

void handleSave() {
  String s = server.arg("ssid"), p = server.arg("pass");
  if (s.length() == 0 || s.length() > 32 || p.length() > 63) return reply(400, "Invalid name or password");
  strlcpy(newSsid, s.c_str(), sizeof(newSsid));
  strlcpy(newPass, p.c_str(), sizeof(newPass));
  pending = true;
  actionAt = millis() + 800;   // uttor pathanor por kaj shuru
  wifiNote = "";
  reply(200, "Connecting. Watch the status above.");
}

void handleForget() {
  forgetPending = true;
  actionAt = millis() + 800;
  reply(200, "Forgetting. Use the WaterMonitor hotspot.");
}

// ---------- WiFi ----------
void startAP() {
  WiFi.softAP(AP_SSID, AP_PASS);
  dns.start(53, "*", WiFi.softAPIP());
  Serial.println("Hotspot on: http://192.168.4.1");
}

void beginConnect(const char* s, const char* p) {
  WiFi.disconnect();
  WiFi.begin(s, p);
  connecting = true;
  connectStart = millis();
}

void manageWiFi() {
  unsigned long now = millis();

  if (forgetPending && (long)(now - actionAt) >= 0) {
    forgetPending = false;
    cfg.ssid[0] = cfg.pass[0] = 0;
    saveSettings();
    connecting = false;
    WiFi.disconnect();
    return;
  }
  if (pending && (long)(now - actionAt) >= 0) {
    pending = false;
    beginConnect(newSsid, newPass);
    return;
  }

  if (WiFi.status() == WL_CONNECTED) {
    if (connecting) {
      connecting = false;
      if (newSsid[0] && WiFi.SSID() == newSsid) {   // shothik hole tobei save
        strlcpy(cfg.ssid, newSsid, sizeof(cfg.ssid));
        strlcpy(cfg.pass, newPass, sizeof(cfg.pass));
        saveSettings();
        newSsid[0] = 0;
      }
      wifiNote = "Connected";
      MDNS.begin("watermonitor");
      MDNS.addService("http", "tcp", 80);
      Serial.println("Connected, IP: " + WiFi.localIP().toString());
    }
    lostSince = 0;
    return;
  }

  if (connecting) {
    if (now - connectStart > 20000) {
      connecting = false;
      newSsid[0] = 0;
      wifiNote = "Could not connect, check name and password";
      WiFi.disconnect();                   // khoja bondho, hotspot sthir thake
      lastRetry = now;
    }
    return;
  }
  if (!lostSince) lostSince = now;
  if (cfg.ssid[0] && WiFi.softAPgetStationNum() == 0 &&
      now - lostSince > 30000 && now - lastRetry > 60000) {
    lastRetry = now;                       // keu hotspot e na thakle abar chesta
    beginConnect(cfg.ssid, cfg.pass);
  }
}

// ---------- LCD ----------
void setupLcd() {
  Wire.begin(D2, D1);
  for (uint8_t addr : {0x27, 0x3F}) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      lcd = new LiquidCrystal_I2C(addr, 16, 2);
      lcd->init();
      lcd->backlight();
      Serial.printf("LCD found at 0x%02X\n", addr);
      return;
    }
  }
  Serial.println("LCD not found");
}

void lcdLine(int row, const String& text) {
  char buf[17];
  snprintf(buf, sizeof(buf), "%-16s", text.c_str());
  lcd->setCursor(0, row);
  lcd->print(buf);
}

void updateLcd() {
  static unsigned long last = 0;
  static byte tick = 0;
  if (!lcd || millis() - last < 1000) return;
  last = millis();
  tick = (tick + 1) % 9;

  if (tick >= 6) {                         // 3 sec network
    lcdLine(0, WiFi.status() == WL_CONNECTED ? "IP " + WiFi.localIP().toString() : String("No WiFi"));
    lcdLine(1, "AP 192.168.4.1");
    return;
  }
  if (!fresh()) {                          // 6 sec data
    lcdLine(0, "Water Monitor");
    lcdLine(1, "Waiting for Uno");
    return;
  }
  const char* words[] = {"Clear", "Cloudy", "Dirty", "Check"};
  int state = turbState();
  String top = "T:" + (isnan(rawTemp) ? String("--") : String(rawTemp + cfg.tempOffset, 1));
  top += "C pH:" + String(phNow(), 1);
  String bottom = "TDS:" + (isnan(rawTds) ? String("--") : String(tdsNow(), 0));
  bottom += " " + String(state < 0 ? "--" : words[state]);
  lcdLine(0, top);
  lcdLine(1, bottom);
}

void setup() {
  Serial.begin(9600);
  uno.begin(9600, SWSERIAL_8N1, D7, -1, false, 256);
  loadSettings();
  setupLcd();

  WiFi.persistent(false);
  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.hostname("watermonitor");
  startAP();
  if (cfg.ssid[0]) beginConnect(cfg.ssid, cfg.pass);

  server.on("/", []() { server.send_P(200, "text/html; charset=utf-8", DASHBOARD_HTML); });
  server.on("/wifi", []() { server.send_P(200, "text/html; charset=utf-8", WIFI_HTML); });
  server.on("/style.css", []() { server.send_P(200, "text/css", STYLE_CSS); });
  server.on("/data", handleData);
  server.on("/scan", handleScan);
  server.on("/status", handleStatus);
  server.on("/cal", HTTP_POST, handleCal);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/forget", HTTP_POST, handleForget);
  server.onNotFound([]() {
    if (server.client().localIP() == WiFi.softAPIP()) {   // phone e nije theke dashboard khulbe
      server.sendHeader("Location", "http://192.168.4.1/");
      server.send(302, "text/plain", "");
    } else {
      server.send(404, "text/plain", "Not found");
    }
  });
  server.begin();
}

void loop() {
  readUno();
  dns.processNextRequest();
  server.handleClient();
  MDNS.update();
  manageWiFi();
  updateLcd();
}
