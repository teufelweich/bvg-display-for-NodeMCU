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
  // Measure visible ink, including descenders, ignoring faint fringe pixels.
  int centerOffset(int h) const {
    int lo=face.height,hi=-1;
    const int stride=(face.height+1)/2;
    for (const char *p=text;*p;++p)
      for (int i=face.offset[*p-32];i<face.offset[*p-31];i+=stride)
        for (int y=0;y<face.height;++y) {
          uint8_t pair=pgm_read_byte(face.pixels+i+y/2);
          if ((y%2?pair&15:pair>>4)<6) continue;
          lo=min(lo,y); hi=max(hi,y);
        }
    return hi<0?0:(h-lo-hi)/2-(h-face.height)/2;
  }
};

static uint16_t blend(uint16_t fg,uint16_t bg,int a) {
  auto channel=[&](int shift,int mask) {
    return ((((fg>>shift)&mask)*a+((bg>>shift)&mask)*(15-a)+7)/15)<<shift;
  };
  return channel(11,31)|channel(5,63)|channel(0,31);
}

static void strip(int id,int cx,int cy,int w,int h,std::initializer_list<Run> runs,bool badge=false,int baselineOffset=0,uint16_t dot=0,bool centerInk=false) {
  static uint32_t previous[16]{};
  uint32_t hash=2166136261u;
  auto mix=[&](uint32_t val){ hash=(hash^val)*16777619u; };
  int total=0;
  mix(dot);
  for (auto &r:runs) {
    mix(r.face.height); mix(r.ink);
    for (const char *p=r.text;*p;++p) mix(*p);
    total+=r.width();
  }
  if (previous[id]==hash) return;
  previous[id]=hash;
  if (centerInk) baselineOffset=runs.begin()->centerOffset(h);
  const int margin=dot?8:0;
  const int textWidth=min(w-margin,total);
  const int left=(w-margin-textWidth)/2;
  uint16_t pixels[192];
  lcd.startWrite();
  lcd.setAddrWindow(cx-w/2,cy-h/2,w,h);
  for (int y=0;y<h;++y) {
    int edge=min(y,h-1-y);
    int radius=badge?(edge==0?4:edge==1?2:edge<4?1:0):0;
    for (int x=0;x<w;++x) pixels[x]=badge && x>=radius && x<w-radius?yellow:0;
    if (dot) {
      // Five-pixel recording light with anti-aliased edges.
      constexpr uint8_t coverage[3][3]={{15,15,14},{15,15,11},{14,11,2}};
      int dy=abs(y-(h/2+baselineOffset-(h==40?3:2)));
      if (dy<=2) for (int x=0;x<5;++x)
        pixels[left+x]=blend(dot,0,coverage[dy][abs(x-2)]);
    }
    int pos=0;
    for (auto &r:runs) {
      auto &f=r.face;
      int stride=(f.height+1)/2;
      int yy=y-(h-f.height)/2-baselineOffset;
      for (const char *p=r.text;*p;++p) {
        for (int i=f.offset[*p-32];i<f.offset[*p-31];i+=stride,++pos) {
          if (yy<0 || yy>=f.height) continue;
          int x=left+margin+(total>textWidth?pos*textWidth/total:pos);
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
#include "weather_icon.h"

static void frame() {
  constexpr uint16_t divider=0x630C; // neutral grey #606060
  lcd.drawFastHLine(14,119,212,divider);
  lcd.drawFastHLine(14,120,212,divider);
}

static bool clockPulse(uint32_t ms) {
  const int visible=ms%1000<500;
  static int previous=-1;
  if (previous==visible) return false;
  previous=visible;
  uint16_t ink=visible?0xE73C:0;
  // Pixel coverage of a small disc, with soft corners and a solid centre.
  uint16_t corner=blend(ink,0,5), edge=blend(ink,0,13);
  uint16_t pixels[]={corner,edge,corner, edge,ink,edge, corner,edge,corner};
  lcd.startWrite();
  for (int y:{207,215}) {
    lcd.setAddrWindow(119,y,3,3);
    lcd.pushColors(pixels,9,true);
  }
  lcd.endWrite();
  return true;
}

static void render(time_t now,const char *state) {
  constexpr uint16_t light=0xE73C;
  char clock[12];
  tm local{};
  localtime_r(&now,&local);
  strftime(clock,sizeof(clock),"%H:%M",&local);
  bool normal=!strcmp(state,"BVG") || !strcmp(state,"VBB") || !strcmp(state,"Demo");
  if (normal && weather::current.valid(now)) {
    char temp[12];
    snprintf(temp,sizeof(temp),"%d~C",weather::current.degrees); // atlas 126 = degree
    // Keep the icon and text in separate regions during ordinary updates.
    strip(0,134,29,42,19,{{mediumFace,temp,light}});
    weather::icon(weather::current.sky);
  } else {
    weather::icon(weather::Unknown);
    strip(0,122,29,66,19,{{smallFace,state,grey}});
  }
  for (int row=0;row<2;++row) {
    int id=1+row*7, top=row?140:99, y=row?175:63;
    Bus a=board.next(row,0,now), b=board.next(row,1,now);
    arcs::departure(row,now,a.at,millis());
    Route line=a.at?a.line:row?B170:U181;
    const Selection &sel=selections[row];
    const char *badge=*sel.line?sel.line:lines[line];
    const char *destination=sel.label;
    if (!*destination || (!row && !*sel.line && !strcmp(destination,"U W.-Schreiber-Pl.")))
      destination=row?"S Priesterweg":"U Walther-Schreiber-Platz";
    bool wide=Run{mediumFace,destination,yellow}.width()>116;
    strip(id,wide?41:64,top,38,22,{{strlen(badge)>3?smallFace:mediumFace,badge,0}},true,0,0,true);
    strip(id+1,142,top,wide?156:116,20,{{wide?normalFace:mediumFace,destination,yellow}},false,0,0,true);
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
      uint16_t dot=bus.at?(bus.live?0xf800:grey):0;
      strip(id+2+col,col?160:81,col?y+11:y,col?72:76,col?26:40,
            {{font,number,ink},{normalFace,bus.at?(s<60?" s":" min"):"",light}},false,col || !row?0:4,dot);
    }
    if (b.at) {
      if (a.line!=b.line) snprintf(label,sizeof(label),"n\177chster %s in",lines[b.line]);
    }
    strip(id+4,160,y-10,80,14,{{smallFace,label,light}});
  }
  clock[2]=0;
  // Two 10 px digits per side, one clear column on either side of the colon.
  strip(15,108,212,20,19,{{mediumFace,now?clock:"--",light}});
  strip(14,133,212,20,19,{{mediumFace,now?clock+3:"--",light}});
}
