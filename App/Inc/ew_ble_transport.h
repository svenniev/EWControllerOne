#pragma once
#include "tl.h"
/* The transport packet includes linked-list pointers before the wire event.
 * Use the declared field, never a UART-packet cast of the packet base. */
static inline TL_Evt_t *ew_ble_transport_event(TL_EvtPacket_t *packet) {
    return &packet->evtserial.evt;
}
