#pragma once
// BMV-712 = 000, MPPT = 001 i RUT Display 4 v0.6.1.
bool nmeaNumber(const char*, double&);
struct BatDataRut {
  double val[10]={};
  uint32_t stamp[10]={};
  bool valid[10]={};
};
static BatDataRut batDataRut;
static portMUX_TYPE batMutexRut=portMUX_INITIALIZER_UNLOCKED;
static const char* const batLabelRut[]={"SOC","BATTERI","STROM","FORBRUK.","SOL","SOL IDAG"};
static const char* const batUnitRut[]={"%","V","A","Ah","W","kWh","min","C","V","A"};
static const int batDecimalsRut[]={1,2,2,1,0,2,0,1,2,1};
static bool batParseRut(char** f,int count){
  bool xdr=!strcmp(f[0],"IIXDR"),b=!strcmp(f[0],"PRUTB"),s=!strcmp(f[0],"PRUTS");
  if(!xdr&&!b&&!s)return false;
  if((xdr&&(count<5||(count-1)%4))||(b&&count!=4)||(s&&count!=3))return false;
  BatDataRut update;
  unsigned mask=0;
  auto take=[&](int i,const char* str,double lo,double hi){
    mask|=1U<<i;
    double v=0;
    update.valid[i]=nmeaNumber(str,v)&&v>=lo&&v<=hi;
    update.val[i]=v;
  };
  if(b){take(0,f[1],0,100);take(3,f[2],-104858,0);take(6,f[3],0,65534);}
  if(s){take(4,f[1],0,65534);take(5,f[2],0,655.34);}
  if(xdr)for(int j=1;j+3<count;j+=4){
    const char* name=f[j+3];
    if(!strcmp(f[j],"U")&&!strcmp(f[j+2],"V")){
      if(!strcmp(name,"BATVOLT000"))take(1,f[j+1],0,100);
      if(!strcmp(name,"BATVOLT001"))take(8,f[j+1],0,100);
    }
    if(!strcmp(f[j],"I")&&!strcmp(f[j+2],"A")){
      if(!strcmp(name,"BATCURR000"))take(2,f[j+1],-4200,4200);
      if(!strcmp(name,"BATCURR001"))take(9,f[j+1],-3300,3300);
    }
    if(!strcmp(name,"BATTEMP000")&&!strcmp(f[j],"C")&&!strcmp(f[j+2],"C"))take(7,f[j+1],-100,200);
  }
  uint32_t t=millis();
  portENTER_CRITICAL(&batMutexRut);
  for(int i=0;i<10;i++)if(mask&(1U<<i)){
    batDataRut.val[i]=update.val[i];batDataRut.valid[i]=update.valid[i];batDataRut.stamp[i]=t;
  }
  portEXIT_CRITICAL(&batMutexRut);
  return true;
}
static bool batFormatRut(const BatDataRut& d,int i,uint32_t now,char* text,size_t size){
  if(!d.valid[i]||uint32_t(now-d.stamp[i])>=10000){snprintf(text,size,"---");return false;}
  snprintf(text,size,"%.*f",batDecimalsRut[i],d.val[i]);return true;
}
