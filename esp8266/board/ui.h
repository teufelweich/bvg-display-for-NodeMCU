#pragma once
#include "glyphs.h"

// One scanline of RGB565, with 4-bit glyph coverage in flash.
struct Run {
  const Face &face;
  const char *text;
  uint16_t ink;
  int width() const {
    int w=0;
    for (const char *p=text;*p;++p)
      w+=(face.offset[*p-31]-face.offset[*p-32])/((face.height+1)/2);
    return w;
  }
};

static uint16_t blend(uint16_t fg,uint16_t bg,int a) {
  auto channel=[&](int shift,int mask) {
    return ((((fg>>shift)&mask)*a+((bg>>shift)&mask)*(15-a)+7)/15)<<shift;
  };
  return channel(11,31)|channel(5,63)|channel(0,31);
}

static void strip(int id,int cx,int cy,int w,int h,std::initializer_list<Run> runs,bool badge=false,int baselineOffset=0) {
  static uint32_t previous[16]{};
  uint32_t hash=2166136261u;
  auto mix=[&](uint32_t val){ hash=(hash^val)*16777619u; };
  int total=0;
  for (auto &r:runs) {
    mix(r.face.height); mix(r.ink);
    for (const char *p=r.text;*p;++p) mix(*p);
    total+=r.width();
  }
  if (previous[id]==hash) return;
  previous[id]=hash;
  uint16_t pixels[192];
  lcd.startWrite();
  lcd.setAddrWindow(cx-w/2,cy-h/2,w,h);
  for (int y=0;y<h;++y) {
    int edge=min(y,h-1-y);
    int radius=badge?(edge==0?4:edge==1?2:edge<4?1:0):0;
    for (int x=0;x<w;++x) pixels[x]=badge && x>=radius && x<w-radius?yellow:0;
    int pos=0;
    for (auto &r:runs) {
      auto &f=r.face;
      int stride=(f.height+1)/2;
      int yy=y-(h-f.height)/2-baselineOffset;
      for (const char *p=r.text;*p;++p) {
        for (int i=f.offset[*p-32];i<f.offset[*p-31];i+=stride,++pos) {
          if (yy<0 || yy>=f.height) continue;
          int x=total>w?pos*w/total:pos+(w-total)/2;
          uint8_t pair=pgm_read_byte(f.pixels+i+yy/2);
          int a=yy%2?pair&15:pair>>4;
          if (a) pixels[x]=blend(r.ink,pixels[x],a);
        }
      }
    }
    lcd.pushColors(pixels,w,true);
  }
  lcd.endWrite();
}

#include "arcs.h"

static void frame() {
  constexpr uint16_t divider=0x630C; // neutral grey #606060
  lcd.drawFastHLine(14,119,212,divider);
  lcd.drawFastHLine(14,120,212,divider);
}

static void render(time_t now,const char *state) {
  constexpr uint16_t light=0xE73C;
  char clock[12];
  tm local{};
  localtime_r(&now,&local);
  strftime(clock,sizeof(clock),"%H:%M",&local);
  strip(0,120,26,56,19,{{mediumFace,now?clock:"--:--",light}});
  for (int row=0;row<2;++row) {
    int id=1+row*7, top=row?140:55, y=row?175:87;
    Bus a=board.next(row,0,now), b=board.next(row,1,now);
    arcs::departure(row,now,a.at,millis());
    Route line=a.at?a.line:row?B170:U181;
    strip(id,64,top,38,22,{{mediumFace,lines[line],0}},true);
    if (row) strip(id+1,140,top,108,20,{{mediumFace,"S Priesterweg",yellow}});
    else strip(id+1,142,top,114,18,{{normalFace,"U W.-Schreiber-Pl.",yellow}});
    // The font atlas maps ä to slot 127.
    char label[24]="n\177chster in";
    for (int col=0;col<2;++col) {
      Bus bus=col?b:a;
      int s=bus.at?int(bus.at-now):0;
      char number[12];
      if (!bus.at) strcpy(number,"--");
      else if (s<60) snprintf(number,sizeof(number),"%2d",s);
      else snprintf(number,sizeof(number),"%d",s/60);
      uint16_t ink=bus.at?colour(s,false,curves[row]):grey;
      const Face &font=col || s>=6000?secondFace:bigFace;
      strip(id+2+col,col?160:78,col?y+11:y,col?72:76,col?26:40,
            {{font,number,ink},{normalFace,bus.at?(s<60?" s":" min"):"",light}},false,col?0:4);
    }
    if (b.at) {
      if (a.line!=b.line) snprintf(label,sizeof(label),"n\177chster %s in",lines[b.line]);
      if (!b.live) strcat(label," Plan");
    }
    strip(id+4,160,y-10,80,14,{{smallFace,label,light}});
    strip(id+5,78,y+26,32,12,{{smallFace,a.at && !a.live?"Plan":"",grey}});
  }
  strip(15,120,213,74,14,{{smallFace,state,grey}});
}
