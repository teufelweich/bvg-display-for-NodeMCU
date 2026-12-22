#include <cassert>
#include <cstdio>
#include "../esp8266/board/weather.h"
#include "../esp8266/board/feed.h"
using namespace weather;

struct Input {
  FILE *file;
  int read() { return fgetc(file); }
  size_t readBytes(char *dst,size_t size) { return fread(dst,1,size,file); }
};

static void check(const char *codes,int day,Sky expected,time_t now=1797893100) {
  char json[512];
  long hour=long(now/3600*3600);
  snprintf(json,sizeof(json),R"({"current":{"time":%ld,"is_day":%d,"temperature_2m":-4.9},"hourly":{"time":[%ld,%ld,%ld,%ld,%ld],"weather_code":[95,%s]}})",
           long(now),day,hour,hour+3600,hour+7200,hour+10800,hour+14400,codes);
  Forecast f;
  assert(parse(json,now,f)==(expected!=Unknown));
  assert(f.sky==expected);
  if (expected!=Unknown) {
    assert(f.degrees==-5 && f.valid(now) && !f.valid(now+3600));
  }
}
int main(int argc,char **argv) {
  check("0,1,1,3",1,Clear);
  check("61,63,3,3",1,Rain);
  check("0,1,2,0",0,Moon);
  check("0,0,0,0",0,FullMoon,948429600);
  check("3,71,85,3",1,Snow);
  check("95,96,99,3",1,Storm);
  check("0,0,null,0",1,Unknown);
  check("2,2,2,2",1,Partial);
  check("45,48,48,1",1,Fog);
  if (argc>1) {
    Input input{fopen(argv[1],"rb")};
    assert(input.file && parse(input,time(nullptr),current));
    printf("Live sample: %d C, icon %d\n",current.degrees,current.sky);
    fclose(input.file);
  }
  if (argc>2) {
    Input input{fopen(argv[2],"rb")};
    bool found=false;
    assert(input.file && visitFeed(input,false,[&](JsonObjectConst item){
      auto loc=item["stop"]["location"];
      found |= loc["latitude"].as<float>()>52 && loc["longitude"].as<float>()>13;
    }));
    assert(found);
    fclose(input.file);
  }
  puts("Weather tests passed");
}
