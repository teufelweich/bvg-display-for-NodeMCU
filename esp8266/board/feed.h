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

// Put back the opening brace after distinguishing an object from an empty
// array. This also works with streams that have no peek() or seek().
template<class Input> struct FeedObject {
  Input &input;
  bool first=true;
  int read() {
    if (!first) return input.read();
    first=false;
    return '{';
  }
  size_t readBytes(char *dst,size_t n) {
    if (!first || !n) return input.readBytes(dst,n);
    *dst=char(read());
    return 1+input.readBytes(dst+1,n-1);
  }
};

// Parse one object at a time. Never commit a partial network response.
template<class Input,class Visitor>
bool visitFeed(Input &input,bool stations,Visitor visit) {
  static StaticJsonDocument<512> filter;
  filter.clear();
  if (stations) {
    filter["id"]=true;
    filter["name"]=true;
    filter["products"]["bus"]=true;
  } else {
    for (auto key: {"plannedWhen","when","delay","cancelled","direction","prognosisType"})
      filter[key]=true;
    filter["line"]["name"]=true;
    filter["line"]["product"]=true;
    filter["stop"]["location"]["latitude"]=true;
    filter["stop"]["location"]["longitude"]=true;
  }
  static StaticJsonDocument<1024> doc;
  auto token=[&]() {
    int c;
    do { c=input.read(); } while (c==' ' || c=='\r' || c=='\n' || c=='\t');
    return c;
  };
  if (!stations) {
    if (token()!='{' || token()!='"') return false;
    for (const char *p="departures\""; *p; ++p)
      if (input.read()!=*p) return false;
    if (token()!=':') return false;
  }
  if (token()!='[') return false;
  for (int i=0;i<64;i++) {
    int next=token();
    if (next==']') return i==0;
    if (next!='{') return false;
    FeedObject<Input> object{input};
    if (deserializeJson(doc,object,DeserializationOption::Filter(filter))) return false;
    visit(doc.as<JsonObjectConst>());
    int sep=token();
    if (sep==']') return true;
    if (sep!=',') return false;
  }
  return false;
}

inline void acceptBus(JsonObjectConst item, Board &out,time_t now,unsigned mask,bool destinationFiltered=false) {
  if (strcmp(item["line"]["product"]|"","bus")) return;
  Bus bus=decode(item);
  if (!bus.at || bus.at<now) return;
  for (int row=0; row<2; ++row) {
    if (!(mask & (1u<<row))) continue;
    const Selection &s=selections[row];
    Bus match=bus;
    if (*s.line) {
      if (strcmp(s.line,item["line"]["name"]|"") || strcmp(s.direction,item["direction"]|"")) continue;
      match.line=row?B170:U181;
    } else if (destinationFiltered) {
      const char *line=item["line"]["name"]|"";
      if (row && !strcmp(line,"170")) match.line=B170;
      else if (!row && !strcmp(line,"181")) match.line=U181;
      else if (!row && !strcmp(line,"N81")) match.line=N81;
      else continue;
    } else if (bus.line==Invalid || (bus.line==B170)!=row) continue;
    out.insert(match,row);
  }
}

template<class Input>
bool parseFeed(Input &input,Board &out,time_t now) {
  return visitFeed(input,false,[&](JsonObjectConst item){acceptBus(item,out,now,3);}) && out.any;
}
