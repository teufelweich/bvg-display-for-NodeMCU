#pragma once
#include "weather.h"

namespace weather {
// Supersample a 24 px icon in one scanline, only when its condition changes.
inline uint16_t sample(Sky sky,float x,float y) {
  constexpr uint16_t snow=0xEFFF,cloud=0xD6FC,blue=0x463F;
  auto disk=[&](float a,float b,float r){return (x-a)*(x-a)+(y-b)*(y-b)<=r*r;};
  if (sky==Unknown) return 0;
  if (sky==Moon || sky==FullMoon) {
    if (sky==Moon) {
      if ((fabsf(x-18)<0.7f && fabsf(y-6)<3) ||
          (fabsf(y-6)<0.7f && fabsf(x-18)<3) || disk(20,12,1)) return yellow;
      if (disk(16,8,8)) return 0;
    }
    if (!disk(11.5f,12,9)) return 0;
    if (sky==FullMoon && (disk(6,12,2)||disk(15,8,1.8f)||disk(12,17,1.4f))) return 0xC638;
    return 0xFFFA;
  }
  bool wet=sky==Rain || sky==Snow || sky==Storm;
  float cy=wet?9:sky==Fog?10:sky==Partial?15:13;
  if (sky!=Clear && (disk(6,cy,4.5f) || disk(11,cy-2,6) ||
      disk(18,cy+0.5f,4.5f) || (x>=6 && x<=18 && y>=cy && y<=cy+4.5f))) return cloud;
  if (sky==Clear || sky==Partial) {
    float a=sky==Clear?12:9;
    float dx=fabsf(x-a),dy=fabsf(y-a), d=dx*dx+dy*dy;
    if (d<=(sky==Clear?33:19) || (d>(sky==Clear?52:32) && d<(sky==Clear?120:75) &&
        (dx<0.9f || dy<0.9f || fabsf(dx-dy)<1.2f))) return yellow;
  }
  if (sky==Fog && ((x>2 && x<18 && fabsf(y-17)<1) || (x>6 && x<22 && fabsf(y-21)<1))) return cloud;
  if (sky==Storm && ((y>=14 && y<18 && x>17-y/2 && x<24-y/1.5f) ||
      (y>=18 && y<23 && x>15-(y-18)*0.8f-3 && x<16-(y-18)*1.5f))) return yellow;
  for (int i=0;i<3 && wet;++i) {
    float dx=x-6-6*i,dy=y-18-(i==1?2:0);
    if (sky==Snow && dx*dx+dy*dy<5.5f && (fabsf(dx)<0.6f || fabsf(fabsf(dy)-fabsf(dx)*0.55f)<0.6f)) return snow;
    if (sky!=Snow && (sky!=Storm || i!=1) && fabsf(dx+dy*0.36f)<1 && fabsf(dy)<2.4f) return blue;
  }
  return 0;
}
static void icon(Sky sky) {
  static int last=-1;
  if (last==sky) return;
  last=sky;
  uint16_t row[24];
  lcd.startWrite();
  lcd.setAddrWindow(89,17,24,24);
  for(int y=0;y<24;++y) {
    for(int x=0;x<24;++x) {
      unsigned red=0,green=0,blue=0;
      for(int a=0;a<3;++a) for(int b=0;b<3;++b) {
        uint16_t ink=sample(sky,x+(a+0.5f)/3,y+(b+0.5f)/3);
        red+=ink>>11;green+=(ink>>5)&63;blue+=ink&31;
      }
      row[x]=(red/9<<11)|(green/9<<5)|(blue/9);
    }
    lcd.pushColors(row,24,true);
  }
  lcd.endWrite();
}
}
