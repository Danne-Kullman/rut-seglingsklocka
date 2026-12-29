#pragma once
#include <Preferences.h>
#include "Digits.h"
int page=-1;
uint8_t touchAddr=0;
String cacheRut[20];
const char* titlesRut[]={"COG","SOG","DJUP","TWA","TWS","GPS UTC","POSITION"};
const char* unitsRut[]={"deg","kn","m","deg","kn","",""};
Preferences prefsRut;
bool nightRut=false,saveRut=false,pwmOk=false;
const bool pwmInverted=true;
uint8_t levelsRut[]={10,25,50,75,100},indexRut[]={3,0};
uint16_t bgRut,inkRut,accentRut,lineRut;
uint16_t *stripeRut=nullptr;
int brightnessRut(){return levelsRut[indexRut[nightRut]];}
void lightRut(){
 int v=(brightnessRut()*254+50)/100;
 pwmOk=WS_CH32_IO::setPwm(Wire,pwmInverted?255-v:v);
}
void labelRut(int x,int y,int size,String s,uint16_t col){
 gfx->setTextSize(size);gfx->setTextColor(col,bgRut);
 gfx->setCursor(x-int(s.length())*3*size,y);gfx->print(s);
}
void frameRut(){
 bgRut=nightRut?0:0x0083; inkRut=nightRut?0xe800:0xffff;
 accentRut=nightRut?0xc000:0x07df;lineRut=nightRut?0x6800:0x0351;
 gfx->fillScreen(bgRut);
 for(auto &s:cacheRut)s="";
 if(page!=-1)return;
 for(int y:{78,176,274,372})gfx->drawFastHLine(28,y,424,lineRut);
 gfx->drawFastVLine(240,78,294,lineRut);
 gfx->drawFastVLine(162,29,39,lineRut);
 gfx->drawFastVLine(310,29,39,lineRut);
 gfx->fillTriangle(42,53,56,31,56,53,inkRut);
 gfx->fillTriangle(59,53,59,38,69,53,inkRut);
 gfx->fillTriangle(40,56,71,56,52,63,inkRut);
 labelRut(110,31,3,"RUT",accentRut);
 gfx->fillCircle(192,48,11,accentRut);
 if(!nightRut)gfx->fillCircle(197,44,10,bgRut);
 else for(int i=-1;i<=1;i+=2){gfx->drawFastVLine(192,48+i*15-2,5,accentRut);gfx->drawFastHLine(192+i*15-2,48,5,accentRut);}
 labelRut(253,38,3,nightRut?"DAG":"NATT",accentRut);
 labelRut(395,40,2,"STATUS",accentRut);
 for(int i=0;i<6;i++)labelRut(135+210*(i%2),87+98*(i/2),2,titlesRut[i],accentRut);
 labelRut(240,380,2,"POSITION",accentRut);
}
void rutInit(){
 stripeRut=(uint16_t*)ps_malloc(416*112*2);
 saveRut=prefsRut.begin("rut4ui",false);
 if(saveRut){
 nightRut=prefsRut.getBool("night",false);
 indexRut[0]=prefsRut.getUChar("day",3);indexRut[1]=prefsRut.getUChar("dark",0);
 for(auto &v:indexRut)if(v>4)v=2;
 }
 frameRut();lightRut();
}
void digitsRut(int id,int cx,int y,int w,int h,String s,int unit){
 if(cacheRut[id]==s)return;
 cacheRut[id]=s;
 int extra=unit==1?20:unit==2?32:unit==3?18:0;
 int total=0;
 for(unsigned i=0;i<s.length();i++)total+=s[i]=='.'||s[i]==':'?29:56;
 float scale=fminf(h/64.f,(w-extra-4.f)/(total>0?total:1));
 int offset=(w-int(total*scale)-extra)/2;
 if(!stripeRut||s=="--"){
  gfx->fillRect(cx-w/2,y,w,h,bgRut);
  labelRut(cx,y+h/2-12,3,s,inkRut);return;
 }
 for(int i=0;i<w*h;i++)stripeRut[i]=bgRut;
 int pos=0;
 for(unsigned i=0;i<s.length();i++){
   char c=s[i];int g=c=='.'?10:c==':'?11:c-'0';
   if(g<0||g>11)continue;
   int advance=g>=10?29:56;
   int start=int(pos*scale),end=int((pos+advance)*scale);
   for(int a=0;a<end-start;a++)for(int b=0;b<int(64*scale);b++){
     int u=int(a/scale)+(56-advance)/2,v=int(b/scale);
     if(u<56&&v<64&&(rutGlyph[g][v*7+u/8]&(128>>(u%8))))
       stripeRut[(b+(h-int(64*scale))/2)*w+offset+start+a]=inkRut;
   }
   pos+=advance;
 }
 gfx->draw16bitRGBBitmap(cx-w/2,y,stripeRut,w,h);
 int ux=cx-w/2+offset+int(total*scale)+extra/2;
 if(unit==1){gfx->drawCircle(ux,y+12,5,inkRut);gfx->drawCircle(ux,y+12,4,inkRut);}
 if(unit==2||unit==3)labelRut(ux,y+h-22,2,unit==2?"kn":"m",inkRut);
}
void fieldRut(int id,int x,int y,int width,int size,String s,uint16_t fg=0){
 int cols=width/(6*size);
 if(s.length()>cols)s="--";
 int left=(cols-s.length())/2;
 String line;
 for(int k=0;k<cols;k++)line+=k>=left && k<left+(int)s.length()?s[k-left]:' ';
 gfx->setTextSize(size); gfx->setTextColor(fg?fg:inkRut,bgRut);
 for(int k=0;k<cols;k++){
   if((cacheRut[id].length()>k?cacheRut[id][k]:' ')==line[k])continue;
   gfx->setCursor(x+(width-cols*6*size)/2+k*6*size,y);
   gfx->write((uint8_t)line[k]);
 }
 cacheRut[id]=line;
}
void rutShow(){
 bool ok=rutLive&&millis()-rutLast<5000;
 auto data=[](int i)->String{
   if(!rutLive||!rutValues.value[i][0]||millis()-rutValues.stamp[i]>=5000)return "--";
   return String(rutValues.value[i]);
 };

 if(page==-1){
   fieldRut(18,76,57,68,2,pwmOk?String(brightnessRut())+"%":String("FEL"),accentRut);
   String state=ok?"OK":"--";
   if(cacheRut[19]!=state){
     gfx->fillCircle(337,47,6,ok?accentRut:lineRut);cacheRut[19]=state;
   }
   int units[]={1,2,3,1,2,0};
   for(int i=0;i<6;i++)digitsRut(i,135+210*(i%2),108+98*(i/2),202,58,data(i),units[i]);
   for(int i=6;i<8;i++){
     String s=data(i);
     if(s.length()>5)s=s.substring(2)+" "+s.substring(0,1);
     fieldRut(i,32,402+(i-6)*23,416,2,s);
   }
 }else if(page==8){
   portENTER_CRITICAL(&rutMux);
   RutStats snapshot=canRut;
   portEXIT_CRITICAL(&rutMux);
   twai_status_info_t st={};
   bool ready=canStarted && twai_get_status_info(&st)==ESP_OK && st.state==TWAI_STATE_RUNNING;
   String a[]={ready?"CAN 250k LISTEN":"CAN STARTFEL",
     String("CAN ")+snapshot.frames+" EXT "+snapshot.extended,
     snapshot.extended?String("PGN ")+snapshot.pgn+" SA "+snapshot.src:String("Ingen 29-bit data"),
     snapshot.extended?String("Senast ")+(millis()-snapshot.last)/1000+" s":String("--"),
     String("Fel ")+st.bus_error_count+" Tap "+(st.rx_missed_count+st.rx_overrun_count)};
   for(int j=0;j<5;j++)fieldRut(j,32,32+j*34,416,2,a[j],j==0?accentRut:inkRut);
   const char* labels[]={"129026 COG/SOG","129025 Position","128267 Djup","130306 Vind","127250 Heading","126992 Tid"};
   for(int j=0;j<6;j++)fieldRut(5+j,32,202+j*33,416,2,String(labels[j])+"  "+snapshot.hits[j]);
   fieldRut(11,32,414,416,3,"TRYCK FOR DATA",accentRut);
 }else if(page==7){
   String rows[]={"RUT HUB 0.7.3",String("Wi-Fi ")+rutSSID,WiFi.localIP().toString(),
     rutMdns?"rut.local mDNS startad":"mDNS av",
     listener>=0?"TCP 10110 NMEA LISTEN":"TCP 10110 NMEA AV",
     apSocketRut>=0?"TCP 10111 AP LISTEN":"TCP 10111 AP AV", vrTest?"VICTRON SIM >":"VICTRON BLE >",
     "TRYCK HAR FOR DATA","USB DEBUG >","CAN / NMEA 2000 >"};
   for(int i=0;i<10;i++){
     if(i==4||i==5)continue;
     fieldRut(i,32,35+i*43,416,3,rows[i],i>=8||i==6||!i?accentRut:inkRut);
   }
   fieldRut(4,32,197,416,3,rows[4],accentRut);
   fieldRut(14,32,223,416,2,String("Klienter ")+clientsRut()+"/4");
   fieldRut(5,32,245,416,3,rows[5],accentRut);
   fieldRut(15,32,271,416,2,apSocketRut>=0?String("Anslutningar ")+apAcceptRut:String(apDiagRut));
 }else if(page==10){
   auto value=[](int k,float v,int precision)->String{
     if(!vr[k].count||millis()-vr[k].last>=10000||!isfinite(v))return "--";
     return vrNum(v,precision);
   };
   auto &b=vr[2].e;auto &s=vr[1].e;
   String rows[]={vrTest?"SIM  BMV-712":"BMV-712 SMART",
    value(2,b.v,2)+" V   "+value(2,b.a,2)+" A",
    value(2,b.soc,1)+" %   "+value(2,b.ah,1)+" Ah",
    value(2,b.minutes,0)+" min   "+value(2,b.temp,1)+" C",
    vrTest?"SIM  SMARTSOLAR":"SMARTSOLAR",
    value(1,s.v,2)+" V   "+value(1,s.a,1)+" A",
    value(1,s.pv,0)+" W   "+value(1,s.kwh,2)+" kWh",
    "< STATUS","BLE DEBUG >"};
   for(int i=0;i<9;i++)fieldRut(i,32,34+i*47,416,3,rows[i],i==0||i==4||i>=7?accentRut:inkRut);
 }else if(page==11){
   fieldRut(0,32,30,416,3,vrScan?"BLE SCAN ON":"BLE SCAN FEL",accentRut);
   for(int k=2;k>=1;k--){
     auto &u=vr[k];int j=(2-k)*5;
     String a[]={String(k==2?"BMV ":"MPPT ")+u.status,u.address+" "+u.rssi+" dBm",
       String("BLE RX ")+u.rx+"   OK "+u.count,
       u.count?String("Senast ")+(millis()-u.last)/1000+" s":String("Inga matvarden")};
     for(int i=0;i<4;i++)fieldRut(1+j+i,32,72+(i+j)*32,416,2,a[i]);
   }
   fieldRut(11,32,365,416,2,String("NMEA skapade ")+vrOut);
   fieldRut(12,32,408,416,3,"< VICTRON",accentRut);
 }else if(page==9){
   String rows[]={"USB DEBUG 115200",String("RX byte ")+bytesRut,
   String("NMEA ")+rutRx.good+" fel "+rutRx.bad,
   rutRx.good?String("Senast ")+(millis()-rutLast)/1000+" s":String("Vantar pa USB"),
   String("TCP ut ")+forwarded+" bort "+drops,
   String(rutRx.last).substring(0,34),String(rutRx.last).substring(34,68),
   String(rutRx.last).substring(68,102),String(rutRx.last).substring(102),
   eventsRut[0],eventsRut[1],eventsRut[2],eventsRut[3],"TRYCK FOR STATUS"};
   for(int i=0;i<14;i++)fieldRut(i,32,32+i*31,416,2,rows[i],i==0||i==13?accentRut:inkRut);
 }else{
   fieldRut(0,32,64,416,6,titlesRut[page],accentRut);
   if(page==6){
     fieldRut(1,32,185,416,4,data(6)); fieldRut(2,32,265,416,4,data(7));
   }else{
     digitsRut(1,240,172,416,112,data(page),0);
     fieldRut(2,32,300,416,4,unitsRut[page],accentRut);
   }
   fieldRut(3,32,406,416,3,"TRYCK FOR DATA",accentRut);
 }
}
void touchRut(){
 static uint32_t poll=0;
 static bool held=false;
 if(millis()-poll<(touchAddr?20:500))return;
 poll=millis();
 if(!touchAddr){
   for(uint8_t a : {0x5D,0x14}){
     Wire.beginTransmission(a);
     if(Wire.endTransmission()==0){touchAddr=a;break;}
   }
   return;
 }
 Wire.beginTransmission(touchAddr);Wire.write(0x81);Wire.write(0x4e);
 if(Wire.endTransmission(false)!=0){touchAddr=0;return;}
 uint8_t b[6];
 if(Wire.requestFrom(touchAddr,(size_t)6)!=6)return;
 for(auto &c:b)c=Wire.read();
 if(!(b[0]&128))return;
 Wire.beginTransmission(touchAddr);Wire.write(0x81);Wire.write(0x4e);Wire.write((uint8_t)0);Wire.endTransmission();
 if(!(b[0]&15)){held=false;return;}
 if(held)return;
 held=true;
 int x=b[2]+256*b[3],y=b[4]+256*b[5];
 if(x>=480||y>=480)return;
 if(invertTouch){x=479-x;y=479-y;}
 eventRut(String("Touch ")+x+" "+y);
 if(page==10)page=y>=375?11:7;
 else if(page==11)page=10;
 else if(page==7&&y>=286&&y<329)page=10;
 else if(page==9)page=7;
 else if(page==7 && y>=414)page=8;
 else if(page==7 && y>=369)page=9;
 else if(page!=-1)page=-1;

 else if(y<78){
   if(x<162){
     auto &v=indexRut[nightRut];v=(v+1)%5;
     lightRut();
     if(saveRut)prefsRut.putUChar(nightRut?"dark":"day",v);
     rutShow();return;
   }
   if(x<310){
     nightRut=!nightRut;
     if(saveRut)prefsRut.putBool("night",nightRut);
     if(nightRut)lightRut();
     frameRut();
     if(!nightRut)lightRut();
     rutShow();return;
   }
   page=7;
 }else if(y>=372)page=6;
 else page=2*((y-78)/98)+(x>=240);
 frameRut();rutShow();
}
