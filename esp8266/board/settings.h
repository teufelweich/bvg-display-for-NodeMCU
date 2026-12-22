#pragma once
#include "model.h"
#include <ArduinoJson.h>

struct Settings {
  uint32_t version=0x4f504e01;
  char ssid[33]{},password[64]{};
  Selection rows[2];
  uint32_t check=0;
  uint32_t checksum() const {
    // Detect incomplete flash writes, not a password protection mechanism.
    uint32_t hash=2166136261u;
    auto bytes=reinterpret_cast<const uint8_t*>(this);
    for (size_t i=0;i<offsetof(Settings,check);++i) hash=(hash^bytes[i])*16777619u;
    return hash;
  }
};

inline bool validStop(const char *id) {
  return strlen(id)>=6 && strlen(id)<=12 && strspn(id,"0123456789")==strlen(id);
}
template<size_t N>
bool copySetting(char (&out)[N],const char *v,bool ascii=false) {
  if (!v || strlen(v)>=N) return false;
  for (const unsigned char *p=(const unsigned char*)v;*p;++p)
    if (*p<32 || *p==127 || (ascii && *p>126)) return false;
  strcpy(out,v);
  return true;
}
inline bool readSelection(JsonObjectConst src,Selection &s) {
  if (!src["red"].is<int>() || !src["green"].is<int>()) return false;
  s.red=src["red"]; s.green=src["green"];
  if (s.red<0 || s.green>60 || s.red>=s.green) return false;
  if (!copySetting(s.stop,src["stop"].as<const char*>()) || !validStop(s.stop) ||
      !copySetting(s.station,src["station"].as<const char*>()) || !*s.station ||
      !copySetting(s.label,src["label"].as<const char*>(),true) || !*s.label ||
      !copySetting(s.line,src["line"].as<const char*>(),true) ||
      !copySetting(s.direction,src["direction"].as<const char*>())) return false;
  if (!*s.line) return !strcmp(s.stop,"900063104") && !*s.direction;
  return *s.direction;
}
