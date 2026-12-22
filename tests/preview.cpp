#include <initializer_list>
#include <cassert>
#include <algorithm>
#include <cmath>
#include "../esp8266/board/model.h"
#include "../esp8266/board/demo.h"
using std::min;
using std::max;
#ifdef _WIN32
#define localtime_r(t,out) localtime_s(out,t)
#endif
#define PROGMEM
#define pgm_read_byte(p) (*(p))
constexpr uint16_t yellow=0xFEA0;
const char *lines[]={"181","N81","170"};
Board board;
uint32_t millis(){return 0;}
struct Mock {
  uint16_t image[240][240]{};
  int x,y,w;
  void startWrite(){}
  void endWrite(){}
  void setAddrWindow(int a,int b,int c,int h){
    for (int i:{a,a+c-1}) for (int j:{b,b+h-1})
      assert((i-120)*(i-120)+(j-120)*(j-120)<=(h==1?118*118:109*109));
    x=a;y=b;w=c;
  }
  void pushColors(uint16_t *p,int n,bool){memcpy(&image[y++][x],p,n*2);}
  void drawSmoothArc(int,int,int r,int ir,int start,int end,int ink,int,bool){
    assert(start!=end);
    for(int j=0;j<240;j++)for(int i=0;i<240;i++){
      double d=hypot(i-120,j-120);
      double a=fmod(atan2(120-i,j-120)*180/3.14159265+360,360);
      if(d<r+1 && d>ir-1 && (start<end?(a>=start && a<=end):(a>=start || a<=end))) {
        double alpha=min(1.,min(r+1-d,d-ir+1));
        image[j][i]=(int((ink>>11)*alpha)<<11)|(int(((ink>>5)&63)*alpha)<<5)|int((ink&31)*alpha);
      }
    }
  }
  void drawFastHLine(int x,int y,int n,int ink){while(n--)image[y][x++]=ink;}
} lcd;
#include "../esp8266/board/ui.h"
int main(int argc,char **){
  for(int s=0;s<=600;++s) assert(fabs(arcs::span(s)-176.0*s/600)<0.0001);
  assert(arcs::span(-1)==0 && arcs::span(720)==176);
  for(int row:{0,1}) {
    int y=row?234:6;
    arcs::update(row,600);
    assert(lcd.image[y][120]==0x07e0);
    for (int s=599;s>1;--s) {
      arcs::update(row,s);
      assert(lcd.image[y][120]==colour(s,false,curves[row]));
      assert(lcd.image[120][6]==0 && lcd.image[120][234]==0);
    }
    arcs::update(row,1);
    assert(lcd.image[y][120]==0xf800);
    arcs::update(row,0);
    assert(lcd.image[y][120]==grey);
    arcs::departure(row,123,0,0);
    assert(lcd.image[y][120]==arcs::track);
    for (int j=1;j<=117;++j) for (int i=3;i<=237;++i) {
      auto pixel=lcd.image[120+(row?j:-j)][i];
      assert((pixel>>11)<=4 && ((pixel>>5)&63)<=8 && (pixel&31)<=4);
    }
    arcs::update(row,300);
    assert(lcd.image[y][120]==0xffe0);
  }
  for (auto face:{smallFace,normalFace,mediumFace,secondFace,bigFace}) {
    auto width=[&](char c){char s[]={c,0}; return Run{face,s,0}.width();};
    for (char c='1';c<='9';++c) assert(width(c)==width('0'));
    if (face.height>19) assert(width(' ')==width('0'));
  }
  time_t now=1797883200;
  arcs::departure(0,now,now,0);
  arcs::departure(1,now,now,0);
  uint32_t start=UINT32_MAX-200;
  arcs::departure(0,now+1,now+601,start);
  arcs::departure(1,now+1,now+301,start);
  assert(arcs::animate(start) && lcd.image[6][120]==grey && lcd.image[234][120]==grey);
  assert(arcs::animate(start+390));
  assert(lcd.image[6][120]==0x07e0 && lcd.image[234][120]==0xffe0);
  assert(lcd.image[63][219]==arcs::track);
  assert(!arcs::animate(start+780));
  assert(lcd.image[63][219]==0x07e0 && lcd.image[177][219]==arcs::track);
  loadDemo(board,now);
  for (auto &row:board.rows) for (auto &bus:row)
    if (bus.at) assert(!bus.delay && !bus.cancelled);
  frame();
  weather::current={weather::Partial,14,now};
  render(now,"Demo");
  if (argc>1) {
    render(now+92,"Demo");
    render(now+93,"Demo");
    auto units=[](){
      unsigned hash=0;
      for (int j=155;j<195;j++) for(int i=78;i<117;i++)
        if(lcd.image[j][i]==0xE73C) hash=hash*31+j*240+i;
      return hash;
    };
    unsigned ref=units();
    assert(ref);
    for(int sec=58;sec>=0;--sec) {
      render(now+152-sec,"Demo");
      assert(units()==ref);
    }
  }
  FILE *f=fopen(".pio/preview.raw","wb");
  fwrite(lcd.image,1,sizeof(lcd.image),f);
  fclose(f);
}
