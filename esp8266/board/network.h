#pragma once
#include "feed.h"
#include "roots.h"
#include "weather.h"

#ifndef HEADLESS_BOARD
#include <Schedule.h>
static bool polling=false;
static unsigned pollBlinks=0;

// Keep the yield callback short, even on the TLS stack. Never touch the
// screen during setup or interrupt a TFT transaction.
static bool blinkDuringPoll() {
  if (polling && clockPulse(millis())) ++pollBlinks;
  return true;
}
#endif

static const char *hosts[]={"v6.bvg.transport.rest","v6.vbb.transport.rest"};
static const char *queryStop(const char *id,const char *direction=nullptr) {
  static char path[164];
  snprintf(path,sizeof(path),"/stops/%s/departures?duration=120&results=48&bus=true&remarks=false&pretty=false%s%s",
           id,direction?"&direction=":"",direction?direction:"");
  return path;
}

struct Reader {
  WiFiClient &stream;
  uint32_t start;
  // Only one HTTP request runs at a time. Keep this off the TLS stack.
  inline static uint8_t bytes[128];
  int pos=0, end=0;
  int read() {
    if (pos<end) return bytes[pos++];
    while (millis()-start<=12000) {
      int available=stream.available();
      if (available>0) {
        end=stream.read(bytes,min(available,int(sizeof(bytes))));
        if (end<=0) return -1;
        pos=1;
        return bytes[0];
      }
      if (!stream.connected()) return -1;
      delay(1);
    }
    return -1;
  }
  size_t readBytes(char *dst,size_t n) {
    size_t i=0;
    for (;i<n;++i) {int c=read(); if(c<0) break; dst[i]=c;}
    return i;
  }
};

static BearSSL::X509List &trustedRoots() {
  static BearSSL::X509List ca(roots);
  return ca;
}

template<class Parse>
static bool getData(const char *host,const char *path,Parse parse) {
  BearSSL::WiFiClientSecure tls;
  tls.setTrustAnchors(&trustedRoots());
  HTTPClient http;
  http.useHTTP10(true);
  http.setTimeout(12000);
  if (!http.begin(tls,host,443,path,true)) return false;
  int status=http.GET();
  bool ok=false;
  if (status==200) {
    Reader reader{http.getStream(),millis()};
    ok=parse(reader);
  }
  if (status<0) Serial.printf_P(PSTR("TLS error code=%d\n"),tls.getLastSSLError());
  http.end();
  Serial.printf_P(PSTR("%s HTTP %d parsed=%d heap=%u\n"),host,status,ok,ESP.getFreeHeap());
  return ok;
}

using Visitor=void(*)(JsonObjectConst);
static bool requestFeed(int source,const char *path,bool stations,Visitor visit) {
  return getData(hosts[source],path,[&](Reader &reader){return visitFeed(reader,stations,visit);});
}

namespace weather {
static float lat=0,lon=0;
static uint32_t due=0;
static void locate(JsonVariantConst location) {
  float x=location["latitude"]|0.0f,y=location["longitude"]|0.0f;
  if (x>0 && x<=90 && y>0 && y<=180) {lat=x;lon=y;}
}
static void poll() {
  if (int32_t(millis()-due)<0) return;
  due=millis()+300000;
  char path[184];
  if (!lat) {
    // Stops with no upcoming departures still have a location.
    snprintf(path,sizeof(path),"/stops/%s?pretty=false",selections[0].stop);
    getData(hosts[0],path,[](Reader &reader){
      StaticJsonDocument<160> filter;
      filter["location"]=true;
      StaticJsonDocument<320> doc;
      if (deserializeJson(doc,reader,DeserializationOption::Filter(filter))) return false;
      locate(doc["location"]);
      return lat!=0;
    });
    if (lat) due=millis()+1000;
    return;
  }
  snprintf(path,sizeof(path),"/v1/forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,is_day&hourly=weather_code&forecast_hours=5&timeformat=unixtime",lat,lon);
  if (getData("api.open-meteo.com",path,[](Reader &r){return parse(r,time(nullptr),current);}))
    due=millis()+900000;
}
}

struct Poll {
  uint32_t due=0, success=0;
  int provider=0, failures=0;
  bool received=false;
};
static Poll polls[2];
static Board candidate;
static unsigned activeMask;
static bool destinationFiltered;
static void pollStation(int index,bool shared) {
  Poll &p=polls[index];
  // Measure the interval between starts. Counting from completion added
  // the full HTTPS latency to every refresh, even on a healthy connection.
  const uint32_t started=millis();
  activeMask=shared?3:1u<<index;
  candidate=Board{};
  const char *direction=*selections[index].line?nullptr:index?"900058102":"900061101";
  destinationFiltered=direction!=nullptr;
  if (requestFeed(p.provider,queryStop(selections[index].stop,direction),false,[](JsonObjectConst item){
    if ((activeMask&1) && !weather::lat) weather::locate(item["stop"]["location"]);
    acceptBus(item,candidate,time(nullptr),activeMask,destinationFiltered);
  })) {
    const time_t now=time(nullptr);
    for (int row=0; row<2; ++row) {
      if (!(activeMask & (1u<<row))) continue;
      memcpy(board.rows[row],candidate.rows[row],sizeof(board.rows[row]));
      for (int col=0; col<2; ++col) {
        Bus bus=board.next(row,col,now);
        if (bus.at) Serial.printf_P(PSTR("Row %d in %ld s (%s)\n"),row+1,long(bus.at-now),bus.live?"prediction":"schedule");
      }
    }
    p.received=true;
    p.failures=0;
    p.success=millis();
    p.due=started+board.refreshInterval(activeMask,now,p.success-started);
  } else {
    p.failures=min(p.failures+1,6);
    p.provider=1-p.provider;
    p.due=millis()+(5000UL<<(p.failures-1));
  }
}
