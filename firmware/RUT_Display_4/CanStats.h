#pragma once
#include <stdint.h>
struct RutStats {
 uint32_t frames=0,extended=0,last=0,pgn=0,hits[6]={};
 unsigned src=0;
 void add(uint32_t id,bool ext,unsigned long now){
   ++frames;
   if(!ext)return;
   ++extended;last=now;src=id&255;
   pgn=(id>>8)&0x3ffff;
   if(((id>>16)&255)<240)pgn&=0x3ff00;
   const uint32_t ids[]={129026,129025,128267,130306,127250,126992};
   for(int i=0;i<6;i++)if(ids[i]==pgn)++hits[i];
 }
};
