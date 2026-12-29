#pragma once
#include <driver/twai.h>
#include "CanStats.h"
static portMUX_TYPE rutMux=portMUX_INITIALIZER_UNLOCKED;
static RutStats canRut;
static bool canStarted=false;
static void canWorkerRut(void*){
 twai_message_t msg;
 while(true){
  if(twai_receive(&msg,pdMS_TO_TICKS(100))!=ESP_OK||msg.rtr)continue;
  uint32_t t=millis();
  portENTER_CRITICAL(&rutMux);
  canRut.add(msg.identifier,msg.extd,t);
  portEXIT_CRITICAL(&rutMux);
 }
}
static void canStartRut(){
 twai_general_config_t g=TWAI_GENERAL_CONFIG_DEFAULT(GPIO_NUM_6,GPIO_NUM_0,TWAI_MODE_LISTEN_ONLY);
 g.tx_queue_len=0;g.rx_queue_len=128;
 twai_timing_config_t t=TWAI_TIMING_CONFIG_250KBITS();
 twai_filter_config_t f=TWAI_FILTER_CONFIG_ACCEPT_ALL();
 esp_err_t e=twai_driver_install(&g,&t,&f);
 if(e==ESP_OK)e=twai_start();
 if(e!=ESP_OK){USBSerial.printf("TWAI error %d\n",int(e));return;}
 canStarted=xTaskCreate(canWorkerRut,"canRx",4096,nullptr,2,nullptr)==pdPASS;
 USBSerial.println(canStarted?"CAN listen only 250k":"CAN task failed");
}
