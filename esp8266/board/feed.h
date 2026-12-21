#pragma once
#include "model.h"
#include <ArduinoJson.h>

inline Bus decode(JsonObjectConst item) {
  Route r=route(item["line"]["product"]|"",item["line"]["name"]|"",item["direction"]|"");
  time_t plan=timestamp(item["plannedWhen"]), expected=timestamp(item["when"]);
  bool cancel=item["cancelled"]|false;
  bool known=item["delay"].is<int>();
  int delay=known ? item["delay"].as<int>() : 0;
  if (expected && plan) delay=int(expected-plan);
  bool live=(expected && (delay!=0 || !strcmp(item["prognosisType"]|"","prognosed"))) ||
            (known && (expected || plan));
  if (cancel) return {plan?plan:expected,0,r,true,false};
  return {expected?expected:(plan?plan+delay:0),delay,r,false,live};
}

// Parse one object at a time. Never commit a partial network response.
template<class Input>
bool parseFeed(Input &input, Board &out,time_t now) {
  static StaticJsonDocument<512> filter;
  for (auto key: {"plannedWhen","when","delay","cancelled","direction","prognosisType"})
    filter[key]=true;
  filter["line"]["name"]=true;
  filter["line"]["product"]=true;
  static StaticJsonDocument<1024> doc;
  auto token=[&]() {
    int c;
    do { c=input.read(); } while (c==' ' || c=='\r' || c=='\n' || c=='\t');
    return c;
  };
  if (token()!='{') return false;
  for (const char *p="\"departures\""; *p; ++p)
    if (input.read()!=*p) return false;
  if (token()!=':' || token()!='[') return false;
  for (int i=0;i<64;i++) {
    if (deserializeJson(doc,input,DeserializationOption::Filter(filter))) return false;
    Bus bus=decode(doc.as<JsonObjectConst>());
    if (bus.at>=now) out.insert(bus);
    int sep=token();
    if (sep==']') return out.any;
    if (sep!=',') return false;
  }
  return false;
}
