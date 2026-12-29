#pragma once
#include <stdint.h>
#include <math.h>
struct EnergyRut {
 float v=NAN,a=NAN,soc=NAN,ah=NAN,minutes=NAN,temp=NAN,pv=NAN,kwh=NAN;
};
static bool decodeRut(int kind,const uint8_t*p,int len,EnergyRut &e){
 if((kind!=1&&kind!=2)||len<(kind==2?15:10))return false;
 auto bits=[&](unsigned off,unsigned n){
   uint32_t v=0;
   for(unsigned j=0;j<n;j++)v|=uint32_t((p[(off+j)/8]>>((off+j)%8))&1)<<j;
   return v;
 };
 e=EnergyRut{};
 auto v=bits(16,16);
 if(v!=32767)e.v=int16_t(v)*0.01f;
 if(kind==2){
   auto t=bits(0,16),i=bits(66,22),ah=bits(88,20),soc=bits(108,10),aux=bits(48,16);
   if(t!=65535)e.minutes=t;
   if(i!=0x3fffff)e.a=(int32_t(i)-(i&0x200000?4194304:0))*0.001f;
   if(ah!=0xfffff)e.ah=-float(ah)*0.1f;
   if(soc<=1000)e.soc=soc*0.1f;
   if(bits(64,2)==2&&aux!=65535)e.temp=aux*0.01f-273.15f;
 }else{
   auto i=bits(32,16),wh=bits(48,16),pv=bits(64,16);
   if(i!=32767)e.a=int16_t(i)*0.1f;
   if(wh!=65535)e.kwh=wh*0.01f;
   if(pv!=65535)e.pv=pv;
 }
 return isfinite(e.v)&&e.v>=0&&e.v<100;
}
