#pragma once
#include <EEPROM.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <DNSServer.h>
#include <qrcode.h>
#include "settings.h"
#include "page.h"
extern "C" {
#include <user_interface.h>
}

namespace portal {
static Settings config;
static bool saved=false,active=false,joining=false;
static uint32_t lastUse=0,restartAt=0,joinAt=0;
static ESP8266WebServer web(IPAddress(192,168,4,1),80);
static DNSServer dns;
static char setupName[18],setupKey[13];
static bool linked=false,mdns=false;
static constexpr char hostname[]="bvg-display";
static constexpr char setupURL[]="http://bvg-display.local/";
static WiFiEventHandler associated, disconnected, dhcpTimeout, gotIP;
static bool waitingForIP=false,dhcpFailed=false;
static unsigned dhcpRetries=0;
static uint32_t dhcpSince=0;
static int reason=0;
static bool online() { return joining && !joinAt && WiFi.isConnected(); }
static bool clockReady() { return time(nullptr)>1700000000; }

static void checkConnection(uint32_t ms) {
  static bool wasOnline=false,hadTime=false;
  static uint32_t lastReport=0;
  static int lastStatus=-1;
  bool connected=online();
  int status=WiFi.status();
  if (status!=lastStatus || (!connected && ms-lastReport>=5000)) {
    lastStatus=status;
    lastReport=ms;
    Serial.printf_P(PSTR("[%lu ms] WiFi status=%d mode=%d channel=%d associated=%d dhcpTimeout=%d reason=%d IP=%s\n"),
      (unsigned long)ms,status,WiFi.getMode(),WiFi.channel(),waitingForIP,dhcpFailed,reason,
      WiFi.localIP().toString().c_str());
  }
  if (connected && !wasOnline) {
    // Start SNTP only once DHCP has supplied a route and DNS servers.
    configTime(TZ_Europe_Berlin,"162.159.200.1","162.159.200.123","time.cloudflare.com");
    Serial.printf_P(PSTR("WiFi connected, channel=%d AP clients=%d, NTP requested\n"),
                  WiFi.channel(),WiFi.softAPgetStationNum());
  }
  // Retry DHCP once, then renew the station association without stopping the setup AP.
  if (!connected && waitingForIP && !joinAt && dhcpRetries &&
      ms-dhcpSince>=30000UL) {
    dhcpSince=ms;
    bool started=WiFi.reconnect();
    Serial.printf_P(PSTR("[%lu ms] No lease, WiFi reconnect=%d\n"),(unsigned long)ms,started);
  } else if (!connected && waitingForIP && !joinAt && !dhcpRetries &&
             ms-dhcpSince>=15000UL) {
    ++dhcpRetries;
    dhcpSince=ms;
    dhcpFailed=false;
    bool stopped=wifi_station_dhcpc_stop();
    bool started=wifi_station_dhcpc_start();
    Serial.printf_P(PSTR("[%lu ms] DHCP retry, stop=%d start=%d\n"),
      (unsigned long)ms,stopped,started);
  }
  if (clockReady() && !hadTime) Serial.println(F("NTP synchronized"));
  hadTime=clockReady();
  wasOnline=connected;
}

static void load() {
  associated=WiFi.onStationModeConnected([](const WiFiEventStationModeConnected &event){
    waitingForIP=true; dhcpFailed=false; reason=0;
    dhcpRetries=0;
    dhcpSince=millis();
    Serial.printf_P(PSTR("[%lu ms] WiFi associated, channel=%u, waiting for DHCP\n"),
                  (unsigned long)millis(),event.channel);
  });
  gotIP=WiFi.onStationModeGotIP([](const WiFiEventStationModeGotIP &event){
    waitingForIP=dhcpFailed=false;
    dhcpRetries=0;
    Serial.printf_P(PSTR("[%lu ms] DHCP assigned IP=%s mask=%s gateway=%s DNS=%s\n"),
      (unsigned long)millis(),event.ip.toString().c_str(),event.mask.toString().c_str(),
      event.gw.toString().c_str(),WiFi.dnsIP().toString().c_str());
  });
  disconnected=WiFi.onStationModeDisconnected([](const WiFiEventStationModeDisconnected &event){
    waitingForIP=false;
    reason=int(event.reason);
    Serial.printf_P(PSTR("[%lu ms] WiFi disconnected, SDK reason=%d\n"),(unsigned long)millis(),reason);
  });
  dhcpTimeout=WiFi.onStationModeDHCPTimeout([](){
    dhcpFailed=true;
    Serial.println(F("DHCP timeout"));
  });
  EEPROM.begin(sizeof(Settings));
  EEPROM.get(0,config);
  saved=config.version==0x4f504e01 && config.check==config.checksum();
  if (!saved) config=Settings{};
  else for(int i=0;i<2;++i) {
    selections[i]=config.rows[i];
    selections[i].apply(i);
  }
  joining=saved;
}
static void setupScreen() {
#ifdef HEADLESS_BOARD
  if (!linked) Serial.printf_P(PSTR("Temporary setup WiFi: %s\nTemporary setup password: %s\n"),setupName,setupKey);
#else
  // 29 modules plus a four-module quiet zone at four pixels per module.
  char payload[64];
  if (linked) strcpy(payload,setupURL);
  else snprintf(payload,sizeof(payload),"WIFI:T:WPA;S:%s;P:%s;;",setupName,setupKey);
  QRCode code;
  uint8_t bits[112];
  lcd.fillScreen(TFT_BLACK);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(yellow,TFT_BLACK);
  lcd.drawString(linked?"2 / 2":"1 / 2",120,17,2);
  if (!qrcode_initText(&code,bits,3,ECC_LOW,payload)) {
    lcd.fillRect(46,30,148,148,TFT_WHITE);
    for(int y=0;y<code.size;++y)
      for(int x=0;x<code.size;++x)
        if(qrcode_getModule(&code,x,y)) lcd.fillRect(62+4*x,46+4*y,4,4,TFT_BLACK);
  }
  lcd.drawString(linked?"Setup starten":setupName,120,187,2);
  lcd.setTextColor(TFT_WHITE,TFT_BLACK);
  lcd.drawString(linked?"bvg-display.local":setupKey,120,203,2);
  lcd.drawString("192.168.4.1",120,219,2);
#endif
}
static void error(const char *message) { web.send(400,"text/plain; charset=utf-8",message); }
static void reply(JsonDocument &doc) {
  String result;
  result.reserve(measureJson(doc));
  serializeJson(doc,result);
  web.send(200,"application/json",result);
}
static void status() {
  DynamicJsonDocument doc(saved?2048:384);
  doc["ready"]=online();
  doc["clock"]=clockReady();
  doc["reason"]=online() || joinAt?0:reason;
  doc["waitingForIP"]=waitingForIP && !online();
  doc["dhcp"]=dhcpFailed && !online();
  doc["wifi"]=int(WiFi.status());
  doc["joining"]=joining;
  if (saved) {
    JsonArray rows=doc.createNestedArray("rows");
    for (auto &s:config.rows) {
      auto r=rows.createNestedObject();
      r["stop"]=s.stop; r["station"]=s.station;
      r["line"]=s.line; r["direction"]=s.direction; r["label"]=s.label;
      r["red"]=s.red; r["green"]=s.green;
    }
  }
  reply(doc);
}

// Scan only in setup mode. Release SDK results before starting HTTPS.
static void networks() {
  int count=WiFi.scanComplete();
  if (web.arg("start")=="1" && count!=WIFI_SCAN_RUNNING && !joinAt)
    count=WiFi.scanNetworks(true,false);
  if (count==WIFI_SCAN_RUNNING) return web.send(200,"application/json","null");
  if (count<0) return error("WLAN-Suche nicht verfügbar. Namen direkt eingeben.");
  DynamicJsonDocument doc(4096);
  auto list=doc.to<JsonArray>();
  for (int i=0;i<count && doc.memoryUsage()+128<doc.capacity();++i) {
    String name=WiFi.SSID(i);
    if (!name.length() || name==setupName) continue;
    JsonArray item=list.createNestedArray();
    item.add(name);
    item.add(WiFi.RSSI(i));
    item.add(WiFi.encryptionType(i)==ENC_TYPE_NONE);
  }
  WiFi.scanDelete();
  reply(doc);
}

// Only retain small, unique station or bus labels while streaming HTTPS.
static DynamicJsonDocument *results=nullptr;
static void addResult(const char *a,const char *b) {
  if (!a || !b || !*a || !*b || results->memoryUsage()+strlen(a)+strlen(b)+160>results->capacity()) return;
  auto list=results->as<JsonArray>();
  for (JsonArray entry:list)
    if (!strcmp(entry[0].as<const char*>(),a) && !strcmp(entry[1].as<const char*>(),b)) return;
  auto row=list.createNestedArray();
  row.add(String(a)); row.add(String(b));
}
static void addStop(JsonObjectConst item) {
  const char *id=item["id"]|"", *name=item["name"]|"";
  if (item["products"]["bus"]==true && validStop(id) && strlen(name)<88) addResult(id,name);
}
static void addDirection(JsonObjectConst item) {
  const char *line=item["line"]["name"]|"", *direction=item["direction"]|"";
  if (item["line"]["product"]=="bus" && strlen(line)<=6 && strlen(direction)<112)
    addResult(line,direction);
}
static void search(bool stops) {
  if (!online()) return error("Keine Verbindung zum Heim-WLAN.");
  if (!clockReady()) return error("WLAN verbunden. Uhrzeit fehlt noch. Suche später erneut starten oder Voreinstellung speichern.");
  String path;
  if (stops) {
    String q=web.arg("q");
    if (q.length()<2 || q.length()>130) return error("Bitte einen Haltestellennamen eingeben.");
    path="/locations?results=10&addresses=false&poi=false&pretty=false&query=";
    path.reserve(path.length()+3*q.length());
    const char hex[]="0123456789ABCDEF";
    for(unsigned i=0;i<q.length();++i) {
      uint8_t c=q[i];
      path+='%';path+=hex[c>>4];path+=hex[c&15];
    }
  } else {
    String stop=web.arg("stop");
    if (!validStop(stop.c_str())) return error("Haltestelle prüfen.");
    path=queryStop(stop.c_str());
  }
  DynamicJsonDocument doc(3584);
  results=&doc;
  bool ok=false;
  for (int i=0;i<2 && !ok;++i) {
    doc.to<JsonArray>();
    ok=requestFeed(i,path.c_str(),stops,stops?addStop:addDirection);
  }
  results=nullptr;
  if (!ok) return error("Keine Daten. Suche erneut versuchen oder Voreinstellung wählen.");
  reply(doc);
}
static void save() {
  if (!online()) return error("Keine Verbindung zum Heim-WLAN.");
  DynamicJsonDocument doc(2048);
  if (deserializeJson(doc,web.arg("rows")) || !doc.is<JsonArray>() || doc.size()!=2)
    return error("Beide Richtungen auswählen.");
  Selection rows[2];
  for(int i=0;i<2;++i)
    if (!readSelection(doc[i],rows[i])) return error("Richtung, Kurzname oder Zeiten prüfen.");
  memcpy(config.rows,rows,sizeof(rows));
  config.check=config.checksum();
  EEPROM.put(0,config);
  if (!EEPROM.commit()) return error("Speichern fehlgeschlagen.");
  web.send(200,"application/json","{}");
  restartAt=millis()+1600;
}
static void handle() {
  if (web.client().localIP()!=WiFi.softAPIP()) return web.send(403);
  if (web.hostHeader()!="192.168.4.1" && web.hostHeader()!="192.168.4.1:80" &&
      web.hostHeader()!="bvg-display.local" && web.hostHeader()!="bvg-display.local:80") {
    web.sendHeader("Location","http://192.168.4.1/");
    return web.send(302);
  }
  web.sendHeader("Cache-Control","no-store");
  web.sendHeader("X-Frame-Options","DENY");
  String path=web.uri();
  if (web.method()==HTTP_GET && path=="/")
    return web.send_P(200,PSTR("text/html; charset=utf-8"),page);
  if (web.method()!=HTTP_POST || web.header("X-OPNV")!="setup") return web.send(403);
  lastUse=millis();
  if (path=="/status") return status();
  if (path=="/networks") return networks();
  if (path=="/connect") {
    String ssid=web.arg("ssid"),pw=web.arg("password");
    if (WiFi.scanComplete()==WIFI_SCAN_RUNNING) return error("WLAN-Suche läuft noch.");
    WiFi.scanDelete();
    if (!ssid.length() || ssid.length()>32 || pw.length()<8 || pw.length()>63)
      return error("WLAN-Name oder Passwort prüfen.");
    memset(config.password,0,sizeof(config.password));
    ssid.toCharArray(config.ssid,sizeof(config.ssid));
    pw.toCharArray(config.password,sizeof(config.password));
    joining=true;
    reason=0; waitingForIP=dhcpFailed=false;
    dhcpRetries=0;
    joinAt=millis()+1000;
    return web.send(200,"application/json","{}");
  }
  if (path=="/stops" || path=="/directions") return search(path=="/stops");
  if (path=="/save") return save();
  web.send(404);
}

static void begin() {
  WiFi.mode(WIFI_AP_STA);
  snprintf(setupName,sizeof(setupName),"OPNV-%06X",ESP.getChipId());
  const char alphabet[]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  for(int i=0;i<12;++i) setupKey[i]=alphabet[ESP.random()&31];
  if (!WiFi.softAP(setupName,setupKey,1,false,1)) { Serial.println(F("AP failed")); return; }
  linked=false;
  setupScreen();
  if (mdns) MDNS.end();
  mdns=MDNS.begin(hostname);
  if (mdns) MDNS.addService("http","tcp",80);
  dns.start(53,"*",WiFi.softAPIP());
  web.collectHeaders("X-OPNV");
  web.onNotFound(handle);
  web.begin();
  active=true;
  lastUse=millis();
  Serial.printf_P(PSTR("Setup AP ready: bvg-display.local / 192.168.4.1 mDNS=%d heap=%u\n"),mdns,ESP.getFreeHeap());
}
static bool service() {
  static uint32_t down=0;
  uint32_t ms=millis();
  checkConnection(ms);
  if (digitalRead(0)==LOW) {
    if (!down) down=ms;
    uint32_t held=ms-down;
    if (held>=1000) {
#ifndef HEADLESS_BOARD
      lcd.fillRect(16,93,208,54,TFT_BLACK);
      lcd.setTextDatum(MC_DATUM);
      lcd.setTextColor(yellow,TFT_BLACK);
      lcd.drawString(held>=12000?"Reset":held>=5000?"Setup":"FLASH halten",120,120,4);
#endif
      delay(80);
      return true;
    }
  } else if (down) {
    uint32_t held=ms-down;
    down=0;
    if (held>=12000) {
      for (unsigned i=0;i<sizeof(Settings);++i) EEPROM.write(i,0);
      if (EEPROM.commit()) ESP.restart();
      return true;
    }
    if (held>=5000 && !active) begin();
    else if (held>=1000) ESP.restart();
  }
  if (!active && saved && !mdns && WiFi.isConnected()) mdns=MDNS.begin(hostname);
  if (mdns) MDNS.update();
  if (!active) return false;
  bool clientPresent=WiFi.softAPgetStationNum()>0;
  if (clientPresent!=linked) {
    linked=clientPresent;
    lastUse=ms;
    setupScreen();
    Serial.println(linked?"Setup URL QR":"Setup WiFi QR");
  }
  if (restartAt && int32_t(ms-restartAt)>=0) ESP.restart();
  if (joinAt && int32_t(ms-joinAt)>=0) {
    joinAt=0;
    WiFi.disconnect(false,false);
    WiFi.setAutoReconnect(true);
    WiFi.begin(config.ssid,config.password);
    Serial.println(F("WiFi join started"));
  }
  if (ms-lastUse>900000) {
    if (saved) ESP.restart();
    web.stop(); dns.stop();
    if (mdns) MDNS.end();
    mdns=false;
    WiFi.softAPdisconnect(true);
    active=false;
#ifndef HEADLESS_BOARD
    lcd.fillScreen(TFT_BLACK);
    lcd.drawString("RST: WLAN Setup",120,120,2);
#endif
    return true;
  }
  dns.processNextRequest();
  web.handleClient();
  delay(1);
  return true;
}
} // namespace portal
