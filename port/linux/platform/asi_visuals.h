#pragma once
#include <stdlib.h>
#include <string.h>

// The launcher resolves data files and pure profile exports before gameplay.
// Only validated numbers cross this boundary. No guest address is a game pointer.
namespace asi_visuals {
enum { FIRST = 22, LAST = 38, COUNT = LAST - FIRST + 1 };
struct Settings {
    bool hud, aim;
    unsigned rgb[3];
    int alpha;
    int distance[COUNT], side[COUNT], lift[COUNT];
    Settings() : hud(false), aim(false), alpha(150) {
        rgb[0]=0x359a47; rgb[1]=0x5db6e5; rgb[2]=0xebec27;
        for (int i=0;i<COUNT;++i) { distance[i]=1470; side[i]=390; lift[i]=100; }
    }
    bool Firearm(int id) const { return aim && id>=FIRST && id<=LAST && id!=34; }
};
inline bool Parse(const char *s, bool safe, Settings &out) {
    out=Settings();
    if (safe || !s || !*s) return false;
    int v[5+3*COUNT];
    for (int i=0;i<5+3*COUNT;++i) {
        char *end=0;
        long n=strtol(s,&end,10);
        if (s==end || end-s>9 || n < -999 || n>0xffffffL) return false;
        if (i==4+3*COUNT ? *end!=0 : *end!=',') return false;
        v[i]=(int)n;
        s=end+1;
    }
    if (v[0]<1 || v[0]>3 || v[4]<0 || v[4]>255) return false;
    Settings tmp;
    tmp.hud=(v[0]&1)!=0; tmp.aim=(v[0]&2)!=0;
    for (int i=0;i<3;++i) {
        if (v[i+1]<0) return false;
        tmp.rgb[i]=v[i+1];
    }
    tmp.alpha=v[4];
    for (int i=0;i<COUNT;++i) {
        int *w=v+5+i*3;
        if (w[0]<650 || w[0]>4000 || w[1]<0 || w[1]>800 || w[2]<-350 || w[2]>500) return false;
        tmp.distance[i]=w[0]; tmp.side[i]=w[1]; tmp.lift[i]=w[2];
    }
    out=tmp;
    return true;
}
extern Settings current;
bool LeftShoulder();
}
