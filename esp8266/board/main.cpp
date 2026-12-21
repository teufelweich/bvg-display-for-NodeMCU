#include <Arduino.h>
#include <TFT_eSPI.h>
#include "model.h"
#ifdef MOCK_BOARD
#include "demo.h"
#endif
#ifndef MOCK_BOARD
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <TZ.h>
#include "roots.h"
#include "feed.h"
#if __has_include("secrets.h")
#include "secrets.h"
#else
#define OPNV_SSID ""
#define OPNV_PASSWORD ""
#endif
#endif

TFT_eSPI lcd;
Board board;
constexpr uint16_t yellow=0xFEA0;
const char *lines[]={"181","N81","170"};

#include "ui.h"
#ifndef MOCK_BOARD
constexpr const char *hosts[]={"v6.bvg.transport.rest","v6.vbb.transport.rest"};
constexpr int preferred=0;
uint32_t due=0, success=0;
int provider=preferred, failures=0;
bool fetch(int source) {
  static BearSSL::X509List ca(roots);
  BearSSL::WiFiClientSecure tls;
  tls.setTrustAnchors(&ca);
  HTTPClient http;
  http.useHTTP10(true);
  http.setTimeout(5000);
  if (!http.begin(tls,hosts[source],443,
      "/stops/900063104/departures?duration=120&results=32&bus=true&remarks=false&pretty=false",true))
    return false;
  int status=http.GET();
  static Board candidate;
  candidate=Board{};
  struct Reader {
    WiFiClient &stream;
    uint32_t start;
    int read() {
      if (millis()-start>12000) return -1;
      while (!stream.available()) {
        if (!stream.connected() || millis()-start>12000) return -1;
        delay(1);
      }
      return stream.read();
    }
    size_t readBytes(char *dst,size_t n) {
      size_t i=0;
      for (;i<n;++i) {int c=read(); if(c<0) break; dst[i]=c;}
      return i;
    }
  } reader{http.getStream(),millis()};
  bool ok=status==200 && parseFeed(reader,candidate,time(nullptr));
  http.end();
  Serial.printf("%s HTTP %d parsed=%d heap=%u\n",hosts[source],status,ok,ESP.getFreeHeap());
  if (ok) board=candidate;
  return ok;
}
#endif

void setup() {
  Serial.begin(9600);
  lcd.init();
  lcd.setRotation(0);

  lcd.fillScreen(TFT_BLACK); frame();
#ifdef MOCK_BOARD
  setenv("TZ","CET-1CEST,M3.5.0,M10.5.0/3",1);
  tzset();
#else
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  if (*OPNV_SSID) WiFi.begin(OPNV_SSID,OPNV_PASSWORD);
  configTime(TZ_Europe_Berlin,"pool.ntp.org","time.cloudflare.com");
#endif
}

void loop() {
  static uint32_t last=UINT32_MAX;
  uint32_t tick=millis()/1000;
  bool animating=arcs::animate(millis());
  if (tick==last) {delay(animating?1:10); return;}
  last=tick;
#ifdef MOCK_BOARD
  const time_t start=1797883200;
  // Show the first refill shortly after boot.
  time_t now=start+(tick+134)%400;
  if (!board.any) loadDemo(board,start);
  render(now,"Demo");
  if (tick%5==0) Serial.printf("OPNV mock uptime=%lu s heap=%u\n",
                              (unsigned long)tick,ESP.getFreeHeap());
#else
  time_t now=time(nullptr);
  if (now<1700000000) now=0;
  bool online=WiFi.isConnected();
  if (!online && *OPNV_SSID && tick && tick%30==0) WiFi.reconnect();
  const char *state=!*OPNV_SSID?"WLAN Setup":!online?"WLAN aus":!now?"NTP":
      !board.any?(failures?"API Fehler":"Laden"):
      (failures || millis()-success>150000)?"Alt":(provider?"VBB":"BVG");
  render(now,state);
  if (online && now && int32_t(millis()-due)>=0 && !arcs::animate(millis())) {
    if (fetch(provider)) {
      failures=0;
      success=millis();
      due=success+120000;
    } else {
      failures=min(failures+1,6);
      provider=1-provider;
      due=millis()+(5000UL<<(failures-1));
    }
  }
#endif
}
