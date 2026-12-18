#include "ew_oled.h"
#include "ew_features.h"
#include "ew_mode.h"
#include "main.h"
#include <string.h>
extern I2C_HandleTypeDef hi2c1;
static uint8_t frame[1024];
static unsigned offset, next;
static bool attempted, drawing, visible;
static uint8_t previous[1024];
static bool send(uint8_t *data,unsigned length) {
    if (HAL_I2C_Master_Transmit(&hi2c1,(uint16_t)(ew_settings_live.word[EG_ADDRESS]<<1),data,(uint16_t)length,5)==HAL_OK) return true;
    ew_state.oled_active=false; ++ew_state.oled_errors; drawing=false; return false;
}
void ew_oled_wake(void) { attempted=false; drawing=false; visible=false; next=HAL_GetTick()+250; }
void ew_oled_sleep(void) {
    if (ew_state.oled_active) { uint8_t off[]={0,0xAE,0x8D,0x10}; (void)send(off,sizeof(off)); }
    ew_state.oled_active=false; drawing=false;
}
void ew_oled_task(unsigned now) {
    if (!ew_settings_live.word[EG_OLED] || !ew_due(now,next)) return;
    unsigned h=ew_settings_live.word[EG_HEIGHT];
    if (!attempted) {
        attempted=true;
        uint8_t init[]={0,0xAE,0xD5,0x80,0xA8,(uint8_t)(h-1),0xD3,0,0x40,0x8D,0x14,
            0x20,2,0xA1,0xC8,0xDA,(uint8_t)(h==32 ? 2 : 0x12),0x81,0x7F,0xD9,0xF1,0xDB,0x40,0xA4,0xA6,0x2E};
        ew_state.oled_active=send(init,sizeof(init)); if (!ew_state.oled_active) return;
    }
    if (!ew_state.oled_active) return;
    if (!drawing) {
        ew_oled_render(frame,h,&ew_state,ew_mode_ble(),now);
        offset=0; drawing=true;
    }
    /* Skip unchanged page chunks, especially while only the ring advances. */
    while (visible && offset<h*16 && !memcmp(previous+offset,frame+offset,32)) offset+=32;
    if (offset==h*16) { drawing=false; next=now+50; return; }
    unsigned column=offset%128, page=offset/128;
    uint8_t pos[]={0,(uint8_t)(0xB0+page),(uint8_t)(column&15),(uint8_t)(0x10+(column>>4))};
    uint8_t data[33]={0x40}; memcpy(data+1,frame+offset,32);
    if (!send(pos,sizeof(pos)) || !send(data,sizeof(data))) return;
    memcpy(previous+offset,frame+offset,32);
    offset+=32; next=now+2;
    if (offset==h*16) {
        if (!visible) {
            uint8_t on[]={0,0xAF};
            if (!send(on,sizeof(on))) return;
            visible=true;
        }
        drawing=false; next=now+50;
    }
}
