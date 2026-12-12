#include "ew_mode.h"
#include "ew_profiles.h"
#include "ew_core.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    ew_settings_load(NULL);
    const uint16_t buttons[]={0,EW_BUTTON_A,EW_BUTTON_B,EW_BUTTON_X,EW_BUTTON_Y};
    for (unsigned i=0;i<5;++i) {
        assert(ew_mode_select(buttons[i],false)==(ew_mode_t)i);
        ew_mode_latch(buttons[i],false);
        assert(ew_mode_ble()==(i<2));
        assert(ew_mode_usb_hid()==(i==2 || i==3));
        assert(ew_mode_mouse()==(i==0 || i==2));
        assert(ew_mode_buttons(buttons[i])==0);
        assert(ew_mode_buttons(0)==0);
        assert(ew_mode_buttons(buttons[i])==buttons[i]);
        assert(ew_mode==(ew_mode_t)i); /* Later presses cannot switch profile. */
    }
    assert(ew_mode_select(0xFFFF,false)==EW_MODE_DIAGNOSTIC);
    assert(ew_mode_select(EW_BUTTON_A|EW_BUTTON_B,false)==EW_MODE_USB_COMBO);
    assert(ew_mode_select(0,true)==EW_MODE_DIAGNOSTIC);
    assert(ew_mode_select(1,false)==EW_MODE_BLE_COMBO);
    assert(ew_battery_percent(0)==0 && ew_battery_percent(3300)==0);
    assert(ew_battery_percent(3800)==50 && ew_battery_percent(3850)==60);
    assert(ew_battery_percent(4200)==100 && ew_battery_percent(5000)==100);
    for (unsigned v=1;v<5000;++v) assert(ew_battery_percent((uint16_t)v)>=ew_battery_percent((uint16_t)(v-1)));
    puts("Mode selection, selector release, transport isolation and battery curve passed");
    return 0;
}
