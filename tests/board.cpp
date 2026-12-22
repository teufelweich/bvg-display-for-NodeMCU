#include <assert.h>
#include "../esp8266/board/feed.h"
#include "../esp8266/board/settings.h"

struct Input {
  FILE *file;
  int read() { return fgetc(file); }
  size_t readBytes(char *d,size_t n) {return fread(d,1,n,file);}
};

int main(int argc,char **argv) {
  auto accepts=[](const char *json) {
    Input src{tmpfile()};
    assert(src.file);
    fputs(json,src.file);
    rewind(src.file);
    bool ok=visitFeed(src,false,[](JsonObjectConst){});
    fclose(src.file);
    return ok;
  };
  assert(accepts(R"({"departures":[ ]})"));
  assert(accepts(R"({ "departures" : [ {} ] })"));
  assert(!accepts(R"({"departures":[)"));
  assert(!accepts(R"({"departures":[{},]})"));
  assert(!accepts(R"({"departures":[null]})"));
  // A delayed 170 can still be coming after its scheduled departure.
  // Keep the following bus in view and advance only after the prediction.
  Input delayed{tmpfile()};
  assert(delayed.file);
  fputs(R"({"departures":[
    {"line":{"product":"bus","name":"170"},"plannedWhen":"2026-12-22T13:24:00+01:00","delay":0},
    {"line":{"product":"bus","name":"170"},"plannedWhen":"2026-12-22T13:14:00+01:00","when":"2026-12-22T13:21:00+01:00","delay":420}
  ]})",delayed.file);
  rewind(delayed.file);
  Board east;
  const auto predicted=timestamp("2026-12-22T13:21:00+01:00");
  assert(visitFeed(delayed,false,[&](JsonObjectConst item){
    acceptBus(item,east,predicted-120,2,true);
  }));
  fclose(delayed.file);
  assert(east.next(1,0,predicted).at==predicted);
  assert(east.next(1,1,predicted).at==predicted+180);
  assert(east.next(1,0,predicted+1).at==predicted+180);
  assert(east.refreshInterval(1,predicted-120,15000)==120000);
  assert(east.refreshInterval(2,predicted-120,15000)==100000);
  assert(east.refreshInterval(3,predicted-90,15000)==70000);
  assert(east.refreshInterval(2,predicted-20,15000)==60000);
  assert(east.refreshInterval(2,predicted+1,15000)==120000);
  for (auto &curve:curves) {
    int t[]={0,120,150,180,210,240,270,300,330,360,600};
    int c[]={0xf800,0xf800,0xf920,0xfa20,0xfba0,0xfd20,0xfe80,0xffe0,0x87e0,0x07e0,0x07e0};
    for (int i=0;i<11;++i) assert(colour(t[i],false,curve)==c[i]);
    for (int i=0;i<500;i++) {
      int a=colour(i,false,curve),b=colour(i+1,false,curve);
      assert((a>>11)>=(b>>11) && (a&2016)<=(b&2016));
      assert(colour(i,true,curve)==grey);
    }
    assert(colour(200,false,curve)!=colour(220,false,curve));
  }
  assert(timestamp("2026-03-29T03:00:00+02:00")-timestamp("2026-03-29T01:59:59+01:00")==1);
  assert(timestamp("2026-10-25T02:00:00+01:00")-timestamp("2026-10-25T02:59:59+02:00")==1);
  assert(route("bus","N81","U Walther-Schreiber-Platz")==N81);
  assert(route("bus","N81","Lichtenrade, Nahariyastr.")==Invalid);
  assert(route("bus","181","Britz, Kielingerstr.")==Invalid);
  assert(route("bus","170","S+U Rathaus Steglitz")==Invalid);
  assert(route("bus","170","U Blaschkoallee via U Ullsteinstr.")==B170);
  assert(route("bus","170","U Ullsteinstr./Ordensmeisterstr.")==B170);
  assert(route("tram","170","S Priesterweg")==Invalid);
  StaticJsonDocument<1024> doc;
  doc["plannedWhen"]="2026-12-21T22:32:00+01:00";
  auto get=[&](){return decode(doc.as<JsonObjectConst>());};
  time_t plan=get().at;
  assert(!get().live);
  doc["delay"]=120;
  assert(get().at==plan+120);
  doc["when"]="2026-12-21T22:34:00+01:00";
  assert(get().at==plan+120 && get().delay==120);
  doc["cancelled"]=true;
  assert(get().at==plan && get().cancelled);
  Board b;
  b.insert({plan+1,0,N81,false,true});
  b.insert({plan,0,U181,false,false});
  assert(b.next(0,0,plan).line==U181 && b.next(0,0,plan+1).line==N81);
  const char *fixture=R"json({"departures":[
    {"line":{"product":"bus","name":"170"},"direction":"S+U Rathaus Steglitz","when":"2026-12-21T22:32:00+01:00"},
    {"line":{"product":"bus","name":"N81"},"direction":"U Walther-Schreiber-Platz","plannedWhen":"2026-12-21T22:32:00+01:00","when":null,"cancelled":true},
    {"line":{"product":"bus","name":"170"},"direction":"Baumschulenstr./Fähre via U Ullsteinstr.","plannedWhen":"2026-12-21T22:32:00+01:00","when":"2026-12-21T22:33:00+01:00","delay":60},
    {"line":{"product":"bus","name":"170"},"direction":"U Blaschkoallee via U Ullsteinstr.","plannedWhen":"2026-12-21T22:42:00+01:00","delay":null}
  ]})json";
  Input sim{tmpfile()};
  assert(sim.file);
  fputs(fixture,sim.file);
  rewind(sim.file);
  Board sample;
  assert(parseFeed(sim,sample,plan));
  assert(!sample.next(0,0,plan).at);
  sample.insert({plan+60,0,U181,true,false});
  sample.insert({plan+120,0,U181,false,true});
  sample.insert({plan+1320,0,N81,false,true});
  assert(sample.next(0,0,plan).at==plan+120);
  assert(sample.next(0,1,plan).at==plan+1320);
  assert(sample.next(0,0,plan+1).at==plan+120);
  assert(sample.rows[1][0].at==plan+60 && sample.rows[1][0].live);
  assert(sample.rows[1][1].at==plan+600 && !sample.rows[1][1].live);
  fclose(sim.file);
  Selection custom;
  assert(!deserializeJson(doc,R"json({"stop":"900063104","station":"Steglitz","line":"170","direction":"S+U Rathaus Steglitz","label":"Rathaus","red":3,"green":9})json"));
  assert(readSelection(doc.as<JsonObjectConst>(),custom));
  custom.apply(0);
  assert(arcSeconds(0)==540 && arcSeconds(1)==360);
  assert(colour(180,false,curves[0])==0xf800 && colour(540,false,curves[0])==0x07e0);
  selections[0]=custom;
  doc["green"]=3;
  assert(!readSelection(doc.as<JsonObjectConst>(),custom));
  Input routes{tmpfile()};
  fputs(fixture,routes.file);
  rewind(routes.file);
  Board both;
  assert(parseFeed(routes,both,plan));
  assert(both.rows[0][0].at==plan && both.rows[1][0].at==plan+60);
  assert(!both.rows[0][1].at);
  fclose(routes.file);
  selections[0]=Selection{};
  Settings settings;
  settings.check=settings.checksum();
  assert(settings.check==settings.checksum());
  settings.rows[1].green=12;
  assert(settings.check!=settings.checksum());
  for(int i=1;i<argc;++i) {
    bool night=!strcmp(argv[i],"--night");
    if (night) { ++i; assert(i<argc); }
    Input input{fopen(argv[i],"rb")};
    Board captured;
    assert(input.file && parseFeed(input,captured,1));
    fclose(input.file);
    if (night) {
      assert(captured.rows[0][1].at && captured.rows[0][1].line==N81);
      assert(!captured.rows[1][0].at);
    } else assert(captured.rows[0][1].at && captured.rows[1][1].at);
    printf("%s: %s\n",argv[i],night?"N81 only":"two per direction");
  }
  puts("Board tests passed");
}
