#pragma once
#include <math.h>

namespace arcs {
constexpr int outer=117, thickness=7, gap=4;
constexpr int inner=outer-thickness, half=(180-gap)/2;
constexpr uint16_t track=0x2104; // RGB565 #202020
constexpr float radians=3.14159265f/180;
static_assert(gap>0 && gap<180 && gap%2==0,"Invalid arc settings");

inline float span(int seconds,int row=0) {
  int duration=arcSeconds(row);
  return 2.0f*half*(seconds<=0?0.0f:seconds>=duration?1.0f:float(seconds)/duration);
}

// TFT_eSPI starts at six o'clock and handles wrapping across zero.
// Its radii are inclusive, so keep the inner boundary exclusive.
static void body(int row,int start,int end,uint16_t ink) {
  if (start>=end) return; // Equal angles mean a full circle in TFT_eSPI.
  int centre=row?360:180;
  lcd.drawSmoothArc(120,120,outer,inner+1,(centre+start)%360,(centre+end)%360,ink,0,true);
}

// The library takes integer degrees. Composite the two fractional tips
// directly onto the track, without erasing and repainting the full arc.
static void tips(int row,float angle,uint16_t ink) {
  constexpr float radius=(outer+inner+1)*0.5f;
  constexpr int pad=thickness/2+4;
  const float sx=sinf(angle*radians), sy=cosf(angle*radians);
  const float tx=radius*sx, ty=radius*sy;
  const int cx=lroundf(tx), cy=lroundf(ty);
  const float limitX=sinf(half*radians), limitY=cosf(half*radians);
  auto coverage=[](float d) {
    float a=(thickness+1)*0.5f-d;
    return a<=0?0:a>=1?15:int(a*15+0.5f);
  };
  uint16_t pixels[2*pad+1];
  lcd.startWrite();
  for (int y=max(1,cy-pad);y<=min(outer,cy+pad);++y) {
    int first=max(0,cx-pad), last=min(outer,cx+pad);
    while (first<=last && first*first+y*y<=inner*inner) ++first;
    while (last>=first && last*last+y*y>=(outer+1)*(outer+1)) --last;
    if (first>last) continue;
    int n=last-first+1;
    for (int x=first;x<=last;++x) {
      float d=fabsf(sqrtf(x*x+y*y)-radius);
      auto distance=[&](float sine,float cosine) {
        if (x*cosine<=y*sine) return d;
        float dx=x-radius*sine, dy=y-radius*cosine;
        return sqrtf(dx*dx+dy*dy);
      };
      int bg=coverage(distance(limitX,limitY));
      // At zero the two rounded tips coincide in a single dot.
      int fg=min(bg,coverage(distance(sx,sy)));
      pixels[x-first]=blend(ink,0,fg)+blend(track,0,bg-fg);
    }
    int screenY=120+(row?y:-y);
    lcd.setAddrWindow(120+first,screenY,n,1);
    lcd.pushColors(pixels,n,true);
    for (int i=0;i<n/2;++i) {
      uint16_t tmp=pixels[i]; pixels[i]=pixels[n-1-i]; pixels[n-1-i]=tmp;
    }
    lcd.setAddrWindow(120-last,screenY,n,1);
    lcd.pushColors(pixels,n,true);
  }
  lcd.endWrite();
}

static void paint(int row,int value,uint16_t ink) {
  static int previous[2]={-1,-1};
  static uint16_t lastInk[2]{};
  int &old=previous[row];
  if (old==value && lastInk[row]==ink) return;
  float angle=span(value,row)*0.5f;
  float before=span(old,row)*0.5f;
  if (old<0) body(row,-half,half,track);
  else if (before-angle>0.5f) {
    body(row,-half,-int(angle),track);
    body(row,int(angle),half,track);
  }
  if (old<0 || before-angle>0.5f) tips(row,half,track);
  if (value && (old<0 || value>old || before-angle>0.5f ||
                ink!=lastInk[row]))
    body(row,-int(angle),int(angle),ink);
  tips(row,angle,ink);
  old=value;
  lastInk[row]=ink;
}

static void update(int row,int seconds) {
  paint(row,max(0,min(seconds,arcSeconds(row))),seconds>0?colour(seconds,false,curves[row]):grey);
}

constexpr uint32_t refillMs=780;
struct Refill {
  time_t departure=0;
  uint32_t start=0, lastFrame=0;
  int target=0;
  uint16_t ink=0;
};
static Refill refill[2];

static void departure(int row,time_t now,time_t at,uint32_t ms) {
  auto &r=refill[row];
  int seconds=at?int(at-now):0;
  bool rollover=r.departure && r.departure<now && at>now && now-r.departure<=5;
  r.departure=at;
  r.target=0;
  if (!at) { paint(row,0,track); return; }
  if (!rollover) { update(row,seconds); return; }
  update(row,0);
  r.start=r.lastFrame=ms;
  r.target=min(arcSeconds(row),seconds);
  r.ink=colour(seconds,false,curves[row]);
}

// Use elapsed time so a slow frame never stretches the transition.
static bool animate(uint32_t ms) {
  bool busy=false;
  for (int row=0;row<2;++row) {
    auto &r=refill[row];
    if (!r.target) continue;
    uint32_t elapsed=ms-r.start;
    if (elapsed>=refillMs) {
      paint(row,r.target,r.ink);
      r.target=0;
      continue;
    }
    busy=true;
    if (ms-r.lastFrame<20) continue;
    r.lastFrame=ms;
    float t=float(elapsed)/refillMs;
    int step=lroundf(r.target*t*t*(3-2*t));
    if (step) paint(row,step,r.ink);
  }
  return busy;
}
} // namespace arcs
