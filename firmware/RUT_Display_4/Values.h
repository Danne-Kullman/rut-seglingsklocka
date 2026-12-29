#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
struct RutValues {
 char value[8][24]={};
 unsigned long stamp[8]={};
 bool number(const char*s,double &v){
   char*e; v=strtod(s,&e); return *s && !*e && isfinite(v) && v>=0;
 }
 bool coord(char*out,const char*s,const char*h,bool lon){
   double v;
   if(!number(s,v)||v>18000||strlen(h)!=1||!strchr(lon?"EW":"NS",*h))return false;
   int d=int(v/100); double m=v-d*100;
   if(m>=60||d+m/60>(lon?180:90))return false;
   if(m>=59.99995){d++;m=0;}
   snprintf(out,24,"%c %02d %07.4f",*h,d,m); return true;
 }
 void parse(const char*line,unsigned long now){
   char b[129]; snprintf(b,sizeof b,"%s",line);
   char *f[24]={b}; int n=1;
   for(char*p=b;*p;p++){
     if(*p=='*'){*p=0;break;}
     if(*p==','&&n<24){*p=0;f[n++]=p+1;}
   }
   if(strlen(b)!=6)return;
   auto is=[&](const char*t){return !strcmp(b+3,t);};
   auto put=[&](int i,double v){
     if(v<0||v>=10000)return;
     snprintf(value[i],24,"%.1f",v);stamp[i]=now;
   };
   double v,w;
   if((is("RMC")&&n>8&&!strcmp(f[2],"A"))||(is("GGA")&&n>6&&atoi(f[6])>0)){
     int k=is("RMC")?3:2;
     char a[24],o[24];
     if(coord(a,f[k],f[k+1],false)&&coord(o,f[k+2],f[k+3],true)){
       strcpy(value[6],a);strcpy(value[7],o);stamp[6]=stamp[7]=now;
     }
     if(is("RMC")){
       if(number(f[7],v))put(1,v);
       if(number(f[8],v)&&v<=360)put(0,v);
     }
   }else if(is("VTG")&&n>6&&(n<=9||strcmp(f[9],"N"))){
     if(number(f[1],v)&&v<=360&&!strcmp(f[2],"T"))put(0,v);
     if(number(f[5],v)&&!strcmp(f[6],"N"))put(1,v);
   }else if(is("DPT")&&n>1&&number(f[1],v))put(2,v);
   else if(is("DBT")&&n>4&&!strcmp(f[4],"M")&&number(f[3],v))put(2,v);
   else if(is("MWV")&&n>5&&!strcmp(f[2],"T")&&!strcmp(f[5],"A")){
     if(number(f[1],v)&&v<=360)put(3,v);
     if(number(f[3],w)){
       if(!strcmp(f[4],"N"))put(4,w);
       if(!strcmp(f[4],"M"))put(4,w*1.943844);
       if(!strcmp(f[4],"K"))put(4,w/1.852);
     }
   }else if(is("MWD")&&n>6&&!strcmp(f[6],"N")&&number(f[5],v))put(4,v);
   if((is("RMC")||is("GGA")||is("ZDA"))&&n>1&&strspn(f[1],"0123456789")==6){
     int h,m,s;
     if(sscanf(f[1],"%2d%2d%2d",&h,&m,&s)==3&&h<24&&m<60&&s<61){
       snprintf(value[5],24,"%02d:%02d:%02d",h,m,s); stamp[5]=now;
     }
   }
 }
};
