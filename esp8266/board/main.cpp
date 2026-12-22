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
#endif

TFT_eSPI lcd;
Board board;
constexpr uint16_t yellow=0xFEA0;
const char *lines[]={"181","N81","170"};

#include "ui.h"
#ifndef MOCK_BOARD
#include "network.h"
#include "setup_portal.h"
#ifndef HEADLESS_BOARD
// Log only changed minute values, including local rollovers between polls.
// Zero means the seconds countdown is visible. -1 means no departure.
static void reportMinutes(time_t now) {
  static int previous[4]={-2,-2,-2,-2};
  bool changed=false;
  for (int i=0;i<4;++i) {
    const time_t at=board.next(i/2,i%2,now).at;
    const int value=at?int((at-now)/60):-1;
    changed |= previous[i]!=value;
    previous[i]=value;
  }
  if (changed)
    Serial.printf_P(PSTR("Minutes %d %d %d %d\n"),previous[0],previous[1],previous[2],previous[3]);
}
#endif
#endif
void setup() {
  Serial.begin(9600);
#ifndef HEADLESS_BOARD
  lcd.init();
  lcd.setRotation(0);

  lcd.fillScreen(TFT_BLACK); frame();
#endif
#ifdef MOCK_BOARD
  setenv("TZ","CET-1CEST,M3.5.0,M10.5.0/3",1);
  tzset();
#else
  WiFi.persistent(false);
  WiFi.hostname(portal::hostname);
  WiFi.mode(WIFI_STA);
  // Keep the receiver awake for group traffic and avoid HT interoperability issues.
  bool awake=WiFi.setSleepMode(WIFI_NONE_SLEEP);
  bool legacy=WiFi.setPhyMode(WIFI_PHY_MODE_11G);
  Serial.printf_P(PSTR("WiFi SDK=%s awake=%d 11g=%d\n"),ESP.getSdkVersion(),awake,legacy);
  pinMode(0,INPUT_PULLUP);
  portal::load();
#ifndef HEADLESS_BOARD
  if (!schedule_recurrent_function_us(blinkDuringPoll,20000))
    Serial.println(F("Clock using loop only"));
#endif
  WiFi.setAutoReconnect(portal::saved);
  if (portal::saved) {
    Serial.printf_P(PSTR("Starting saved WiFi connection, begin status=%d\n"),
                  WiFi.begin(portal::config.ssid,portal::config.password));
  }
  else {
    WiFi.disconnect(false,false);
    portal::begin();
  }
#endif
}

void loop() {
#ifndef MOCK_BOARD
  if (portal::service() || !portal::saved) { delay(1); return; }
#endif
  static uint32_t last=UINT32_MAX;
  uint32_t tick=millis()/1000;
  bool animating=false;
#ifndef HEADLESS_BOARD
  animating=arcs::animate(millis());
  clockPulse(millis());
#endif
  if (tick==last) {delay(animating?1:10); return;}
  last=tick;
#ifdef MOCK_BOARD
  const time_t start=1797883200;
  // Show the first refill shortly after boot.
  time_t now=start+(tick+134)%400;
  if (!board.any) loadDemo(board,start);
  weather::current={weather::Partial,14,now};
  render(now,"Demo");
  if (tick%5==0) Serial.printf_P(PSTR("OPNV mock uptime=%lu s heap=%u\n"),
                              (unsigned long)tick,ESP.getFreeHeap());
#else
  time_t now=time(nullptr);
  if (now<1700000000) now=0;
  bool online=WiFi.isConnected();
  bool shared=*selections[0].line && *selections[1].line &&
              !strcmp(selections[0].stop,selections[1].stop);
  const char *state=!online?"WLAN aus":!now?"NTP":polls[0].provider?"VBB":"BVG";
  int pending=-1;
  const uint32_t ms=millis();
  if (online && now) {
    bool loading=false,failed=false,stale=false;
    for (int i=0;i<(shared?1:2);++i) {
      const auto &p=polls[i];
      loading |= !p.received;
      failed |= !p.received && p.failures;
      stale |= p.received && (p.failures || ms-p.success>150000);
      // Serve the most overdue row first, including across millis() wrap.
      if (int32_t(ms-p.due)>=0 && (pending<0 || ms-p.due>ms-polls[pending].due))
        pending=i;
    }
    if (failed) state="API Fehler";
    else if (loading) state="Laden";
    else if (stale) state="Alt";
  }
#ifndef HEADLESS_BOARD
  render(now,state);
  reportMinutes(now);
#endif
  static const char *lastState=nullptr;
  if (lastState!=state || tick%30==0) {
    Serial.printf_P(PSTR("Live %lu s: %s, heap=%u\n"),(unsigned long)tick,state,ESP.getFreeHeap());
    lastState=state;
  }
  if (online && now && (pending>=0 || int32_t(ms-weather::due)>=0) &&
      digitalRead(0)==HIGH && !arcs::animate(millis())) {
#ifndef HEADLESS_BOARD
    pollBlinks=0;
    uint32_t started=millis();
    polling=true;
#endif
    if (pending>=0) pollStation(pending,shared);
    else weather::poll();
#ifndef HEADLESS_BOARD
    polling=false;
    if (millis()-started>=500)
      Serial.printf_P(PSTR("Poll %lu ms, colon toggles=%u\n"),(unsigned long)(millis()-started),pollBlinks);
#endif
  }
#endif
}
