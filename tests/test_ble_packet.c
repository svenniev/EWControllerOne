#include <stdint.h>
#include <stddef.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
/* Use the vendor packet declarations, with target-compatible packing. */
#pragma pack(push,1)
#include "ew_ble_transport.h"
#pragma pack(pop)
int main(void) {
    uint8_t storage[sizeof(TL_EvtPacket_t)+32];
    memset(storage,0xA5,sizeof(storage));
    TL_EvtPacket_t *packet=(TL_EvtPacket_t*)storage;
    packet->evtserial.type=TL_BLEEVT_PKT_TYPE;
    packet->evtserial.evt.evtcode=0x3E;
    packet->evtserial.evt.plen=4;
    uint8_t *payload=storage+offsetof(TL_EvtPacket_t,evtserial.evt.payload);
    payload[0]=1; payload[1]=0; payload[2]=0x34; payload[3]=0x12;
    TL_Evt_t *event=ew_ble_transport_event(packet);
    assert(event->evtcode==0x3E && event->plen==4);
    assert(event->payload[0]==1 && event->payload[1]==0);
    assert((uint8_t*)event==storage+sizeof(TL_PacketHeader_t)+1);
    /* Queue links must not influence event decoding. */
    memset(storage,0xFF,sizeof(TL_PacketHeader_t));
    assert(ew_ble_transport_event(packet)->evtcode==0x3E);
    puts("BLE event decoding skips actual ST transport queue header");
    return 0;
}
