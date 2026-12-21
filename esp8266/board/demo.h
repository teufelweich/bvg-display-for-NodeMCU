#pragma once
#include "model.h"

// Shared by the device demo and the desktop preview.
inline void loadDemo(Board &board, time_t start) {
  for (int i=0;i<3;++i) {
    board.insert({start+245+1200*i,0,U181,false,true});
    board.insert({start+152+600*i,0,B170,false,true});
  }
}
