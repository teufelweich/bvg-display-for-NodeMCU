#pragma once
#include <time.h>
#include <math.h>
#include <ArduinoJson.h>

namespace weather {
enum Sky { Unknown, Clear, Partial, Cloud, Fog, Rain, Snow, Storm, Moon, FullMoon };
struct Forecast {
  Sky sky=Unknown;
  int degrees=0;
  time_t stamp=0;
  bool valid(time_t now) const {return sky!=Unknown && now>=stamp && now-stamp<3600;}
};
static Forecast current;

inline Sky condition(int code) {
  if (code==0 || code==1) return Clear;
  if (code==2) return Partial;
  if (code==3) return Cloud;
  if (code==45 || code==48) return Fog;
  if (code==95 || code==96 || code==99) return Storm;
  if ((code>=71 && code<=77) || code==85 || code==86) return Snow;
  if ((code>=51 && code<=67) || (code>=80 && code<=82)) return Rain;
  return Unknown;
}

// Approximate a visibly full moon within one day of the mean full phase.
// Epoch 2000-01-21 04:40 UTC. This is only used to style clear nights.
inline bool fullMoon(time_t now) {
  double age=fmod(double(now)-948429600.0,29.53058885*86400);
  return age<=86400 || age>=(29.53058885-1)*86400;
}

template<class Input>
bool parse(Input &input,time_t now,Forecast &out) {
  DynamicJsonDocument doc(1536);
  if (deserializeJson(doc,input)) return false;
  auto sample=doc["current"];
  time_t stamp=sample["time"]|0L;
  if (!sample["temperature_2m"].is<float>() || !sample["is_day"].is<int>() ||
      stamp<=0 || stamp>now || now-stamp>=3600) return false;
  auto hours=doc["hourly"];
  int counts[Storm+1]{},used=0;
  time_t previous=0;
  for (int i=0;i<5 && used<4;++i) {
    time_t when=hours["time"][i]|0L;
    if (when<=now) continue;
    if (when-now>14400 || (previous && when-previous!=3600)) return false;
    previous=when;
    Sky sky=condition(hours["weather_code"][i]|-1);
    if (sky==Unknown) return false;
    ++counts[sky];
    ++used;
  }
  if (used!=4) return false;
  Sky best=Unknown;
  // Equal counts favour precipitation, then the more overcast conditions.
  for (int k=Clear;k<=Storm;++k)
    if (counts[k] && counts[k]>=counts[best]) best=Sky(k);
  if (best==Clear && sample["is_day"].as<int>()==0)
    best=fullMoon(now)?FullMoon:Moon;
  out={best,int(lroundf(sample["temperature_2m"].as<float>())),stamp};
  return true;
}
} // namespace weather
