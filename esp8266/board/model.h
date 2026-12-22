#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

struct Curve { int seconds[5] = {120,180,240,300,360}; };
static Curve curves[2];
inline int arcSeconds(int row) { return curves[row].seconds[4]; }
constexpr uint16_t grey = 0x8410;
inline uint16_t colour(int seconds, bool cancelled, const Curve &curve) {
  constexpr uint16_t rgb[] = {0xf800,0xfa20,0xfd20,0xffe0,0x07e0};
  if (cancelled) return grey;
  auto t = curve.seconds;
  if (seconds <= t[0]) return rgb[0];
  for (int i=1; i<5; ++i) {
    if (seconds > t[i]) continue;
    int span=t[i]-t[i-1], n=seconds-t[i-1];
    auto mix = [&](int shift, int mask) {
      int a=(rgb[i-1]>>shift)&mask, b=(rgb[i]>>shift)&mask;
      return ((a*(span-n)+b*n+span/2)/span)<<shift;
    };
    return mix(11,31)|mix(5,63)|mix(0,31);
  }
  return rgb[4];
}

// Interpret the explicit offset independently of the local clock's DST state.
inline time_t timestamp(const char *s) {
  int y,m,d,h,min,sec,oh=0,om=0;
  char sign;
  if (!s || sscanf(s,"%d-%d-%dT%d:%d:%d%c",&y,&m,&d,&h,&min,&sec,&sign)!=7
      || y<2020 || y>2099 || m<1 || m>12 || d<1 || d>31 || h<0 || h>23 ||
      min<0 || min>59 || sec<0 || sec>59 || strlen(s)<20) return 0;
  if (sign!='Z' && ((sign!='+' && sign!='-') ||
      sscanf(s+20,"%d:%d",&oh,&om)!=2 || oh<0 || oh>14 || om<0 || om>59)) return 0;
  const int before[]={0,31,59,90,120,151,181,212,243,273,304,334};
  time_t days=(y-1970)*365+(y-1969)/4+before[m-1]+d-1+(m>2 && y%4==0);
  return days*86400+h*3600+min*60+sec-(sign=='-'?-1:1)*(oh*3600+om*60);
}

enum Route : uint8_t { U181, N81, B170, Invalid };
struct Selection {
  char stop[13]="900063104";
  char station[88]="Bismarckstr./Bergstr.";
  char line[7]="";
  char direction[112]="";
  char label[23]="";
  int red=2,green=6;
  // Empty line selects the original Berlin route group for this half.
  void apply(int row) const {
    for (int i=0;i<5;++i) curves[row].seconds[i]=red*60+(green-red)*15*i;
  }
};
static Selection selections[2];
inline Route route(const char *product,const char *line,const char *dir) {
  if (strcmp(product,"bus")) return Invalid;
  if (strstr(dir,"Walther-Schreiber-Platz")) {
    if (!strcmp(line,"181")) return U181;
    if (!strcmp(line,"N81")) return N81;
  }
  // Verified downstream stops for both observed eastbound patterns.
  if (!strcmp(line,"170") && !strstr(dir,"Rathaus Steglitz") &&
      (!strncmp(dir,"Baumschulenstr.",15) || !strncmp(dir,"U Blaschkoallee",15)
       || !strcmp(dir,"U Ullsteinstr./Ordensmeisterstr.")
       || !strncmp(dir,"S Priesterweg",13))) return B170;
  return Invalid;
}

struct Bus {
  time_t at;
  int delay;
  Route line;
  bool cancelled, live;
};
struct Board {
  Bus rows[2][8]{};
  bool any=false;
  void insert(Bus bus) {
    insert(bus,bus.line==B170);
  }
  void insert(Bus bus,int row) {
    if (bus.line==Invalid || !bus.at) return;
    any=true;
    if (bus.cancelled) return; // A cancelled-only response supersedes cached trips.
    for (auto &slot:rows[row]) {
      if (!slot.at || bus.at<slot.at) {
        Bus tmp=slot;
        slot=bus;
        bus=tmp;
        if (!bus.at) break;
      }
    }
  }
  Bus next(int row,int index,time_t now) const {
    for (auto &bus:rows[row])
      if (bus.at && bus.at>=now && index--==0) return bus;
    return {};
  }

  // Normally poll every two minutes. Aim for one fresh estimate 35 s
  // before departure, leaving room for a slow response. Never accelerate
  // a successful poll beyond one request per minute for the same feed.
  uint32_t refreshInterval(unsigned mask,time_t now,uint32_t elapsedMs) const {
    uint32_t interval=120000;
    for (int row=0; row<2; ++row) {
      if (!(mask & (1u<<row))) continue;
      const Bus bus=next(row,0,now);
      if (!bus.at || bus.at-now>155) continue;
      const int32_t target=int32_t(elapsedMs)+(int32_t(bus.at-now)-35)*1000;
      if (target<int32_t(interval)) interval=target<60000?60000:target;
    }
    return interval;
  }
};
