#pragma once
static void ritaBatteriRut(){
  BatDataRut d;
  portENTER_CRITICAL(&batMutexRut);
  d=batDataRut;
  portEXIT_CRITICAL(&batMutexRut);
  uint32_t now=millis();
  ritaTopp(true);
  int selected=forstoratInstrument;
  char text[24];
  if(selected>=0&&selected<6){
    int i=selected;
    bool ok=batFormatRut(d,i,now,text,sizeof text);
    textMitt(batLabelRut[i],99,5,FARG_ACCENT);
    int size=15;
    while(strlen(text)*6*size>350&&size>1)--size;
    textMitt(text,231-4*size,size,ok?FARG_TEXT:0xF800);
    textMitt(batUnitRut[i],309,4,0xAD55);
    int extra=i>=4?8:6;
    const char* labels[]={"Tid kvar","Temp","MPPT","MPPT"};
    for(int j=extra;j<extra+2;j++){
      batFormatRut(d,j,now,text,sizeof text);
      char row[48];snprintf(row,sizeof row,"%s  %s %s",labels[j-6],text,batUnitRut[j]);
      textMitt(row,377+36*(j-extra),3,FARG_ACCENT);
    }
    return;
  }
  int w=GRID_BREDD/2;
  for(int r=0;r<3;r++){
    int y=GRID_TOPP+r*GRID_RADHOJD;
    gfx->drawLine(GRID_VANSTER,y,GRID_VANSTER+GRID_BREDD,y,0x4208);
  }
  gfx->drawLine(GRID_VANSTER+w,GRID_TOPP,GRID_VANSTER+w,GRID_TOPP+3*GRID_RADHOJD,0x4208);
  for(int i=0;i<6;i++){
    int x=GRID_VANSTER+(i%2)*w,y=GRID_TOPP+(i/2)*GRID_RADHOJD;
    bool ok=batFormatRut(d,i,now,text,sizeof text);
    rutaText(batLabelRut[i],x,y+10,w,3,FARG_ACCENT);
    int size=8;
    while(int(strlen(text))*6*size>w-20&&size>1)--size;
    rutaText(text,x,y+70-4*size,w,size,ok?FARG_TEXT:0xF800);
    rutaText(batUnitRut[i],x,y+103,w,2,0xAD55);
  }
  textMitt("3 / 6",480,2,0x8410);
}
