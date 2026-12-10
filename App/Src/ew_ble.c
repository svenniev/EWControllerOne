#include "ew_ble.h"
#include "ew_hid.h"
#include "ew_mode.h"
#include "app_common.h"
#include "app_conf.h"
#include "ble.h"
#include "tl.h"
#include "ew_ble_transport.h"
#include "hci_tl.h"
#include "shci.h"
#include "stm32_seq.h"
#include <string.h>

/* STM32CubeWB v1.24.0 CPU2 full BLE stack. No P2P service or GPIO demo hooks. */
#define EW_BLE_NAME "EW Controller One"
#define NO_CONNECTION 0xFFFF
PLACE_IN_SECTION("MB_MEM1") ALIGN(4) static TL_CmdPacket_t command_buffer;
static uint16_t hid_service, gamepad_char, mouse_char, control_char;
static uint16_t battery_service, battery_char;
static uint8_t battery_level;
static uint32_t battery_at, link_check_at;
static bool store_database;
static uint16_t connection=NO_CONNECTION;
static bool advertising_needed, security_needed, suspended, ready;
static bool restore_subscriptions, rebond_needed;
static uint32_t next_report, security_at;
static ew_hid_motion_t motion;
static uint8_t last_gamepad[EW_GAMEPAD_SIZE], last_mouse_buttons;
static uint32_t gamepad_at;

static bool check(uint8_t status) {
    if (!status) return true;
    ew_state.ble_error=status; ew_state.ble_state=4;
    return false;
}
#define CHECK(call) do { if (!check((uint8_t)(call))) return; } while (0)

void hci_cmd_resp_wait(uint32_t timeout) {
    (void)timeout; ew_ble_wait_evt(1U<<CFG_IDLEEVT_HCI_CMD_EVT_RSP_ID);
}
void hci_cmd_resp_release(uint32_t flag) {
    (void)flag; UTIL_SEQ_SetEvt(1U<<CFG_IDLEEVT_HCI_CMD_EVT_RSP_ID);
}
void hci_notify_asynch_evt(void *data) {
    (void)data; UTIL_SEQ_SetTask(1U<<CFG_TASK_HCI_ASYNCH_EVT_ID,CFG_SCH_PRIO_0);
}
static void command_status(HCI_TL_CmdStatus_t status) { (void)status; }

static void reset_session(void) {
    ew_state.ble_encrypted=0; ew_state.ble_subscribed=0;
    suspended=false; security_needed=false;
    restore_subscriptions=false; rebond_needed=false;
    ew_hid_motion_reset(&motion);
    memset(last_gamepad,0xFF,sizeof(last_gamepad)); last_mouse_buttons=0xFF;
}
static void user_event(void *payload) {
    tHCI_UserEvtRxParam *rx=payload;
    /* TL_EvtPacket_t starts with queue links, not an HCI UART header. */
    hci_event_pckt *event=(hci_event_pckt*)ew_ble_transport_event(rx->pckt);
    rx->status=HCI_TL_UserEventFlow_Enable;
    if (event->evt==HCI_DISCONNECTION_COMPLETE_EVT_CODE) {
        hci_disconnection_complete_event_rp0 *e=(void*)event->data;
        if (e->Connection_Handle==connection) {
            ew_haptic_stop();
            connection=NO_CONNECTION; reset_session(); advertising_needed=true;
            ew_state.ble_state=1;
        }
    } else if (event->evt==HCI_ENCRYPTION_CHANGE_EVT_CODE) {
        hci_encryption_change_event_rp0 *e=(void*)event->data;
        if (e->Connection_Handle==connection) {
            ew_state.ble_encrypted=(e->Status==0 && e->Encryption_Enabled!=0);
            restore_subscriptions=ew_state.ble_encrypted!=0;
            if (e->Status) ew_state.ble_error=e->Status;
        }
    } else if (event->evt==HCI_LE_META_EVT_CODE) {
        evt_le_meta_event *meta=(void*)event->data;
        if (meta->subevent==HCI_LE_CONNECTION_COMPLETE_SUBEVT_CODE ||
            meta->subevent==HCI_LE_ENHANCED_CONNECTION_COMPLETE_SUBEVT_CODE) {
            hci_le_connection_complete_event_rp0 *e=(void*)meta->data;
            if (!e->Status) {
                reset_session(); connection=e->Connection_Handle;
                ew_state.ble_state=3; advertising_needed=false;
                security_needed=true; security_at=HAL_GetTick()+1000; link_check_at=0;
            } else { ew_state.ble_error=e->Status; advertising_needed=true; }
        }
    } else if (event->evt==HCI_VENDOR_SPECIFIC_DEBUG_EVT_CODE) {
        evt_blecore_aci *vendor=(void*)event->data;
        if (vendor->ecode==ACI_GATT_ATTRIBUTE_MODIFIED_VSEVT_CODE) {
            aci_gatt_attribute_modified_event_rp0 *e=(void*)vendor->data;
            if (e->Connection_Handle!=connection || e->Offset) return;
            if (e->Attr_Data_Length==2) {
                uint8_t mask=e->Attr_Handle==gamepad_char+2 ? 1 : e->Attr_Handle==mouse_char+2 ? 2 : 0;
                if (e->Attr_Data[0]&1) ew_state.ble_subscribed|=mask;
                else ew_state.ble_subscribed&=(uint8_t)~mask;
                if (mask==2) ew_hid_motion_reset(&motion);
                if (mask) store_database=true;
            }
            if (e->Attr_Handle==control_char+1 && e->Attr_Data_Length==1) {
                if (e->Attr_Data[0]<=1) suspended=e->Attr_Data[0]==0;
                ew_hid_motion_reset(&motion);
            }
        } else if (vendor->ecode==ACI_GAP_PAIRING_COMPLETE_VSEVT_CODE) {
            aci_gap_pairing_complete_event_rp0 *e=(void*)vendor->data;
            if (e->Status) ew_state.ble_error=e->Status;
            link_check_at=0; /* Query actual link security, including bonded reconnects. */
        } else if (vendor->ecode==ACI_GAP_BOND_LOST_VSEVT_CODE) {
            aci_gap_bond_lost_event_rp0 *e=(void*)vendor->data;
            if (e->Connection_Handle==connection) rebond_needed=true;
        }
    }
}
static uint8_t add_char(uint16_t service, uint16_t uuid, uint16_t length,
                        uint8_t properties, uint8_t security, uint16_t *handle) {
    Char_UUID_t id; id.Char_UUID_16=uuid;
    return aci_gatt_add_char(service,UUID_TYPE_16,&id,length,properties,security,
                            GATT_NOTIFY_ATTRIBUTE_WRITE,16,0,handle);
}
static uint8_t add_service(uint16_t uuid, uint8_t attributes, uint16_t *handle) {
    Service_UUID_t id; id.Service_UUID_16=uuid;
    return aci_gatt_add_service(UUID_TYPE_16,&id,PRIMARY_SERVICE,attributes,handle);
}
static uint8_t report_reference(uint16_t handle, uint8_t id) {
    Char_Desc_Uuid_t uuid; uuid.Char_UUID_16=0x2908;
    uint8_t value[2]={id,1}; uint16_t descriptor;
    return aci_gatt_add_char_desc(hid_service,handle,UUID_TYPE_16,&uuid,2,2,value,
        ATTR_PERMISSION_ENCRY_READ,ATTR_ACCESS_READ_ONLY,0,16,0,&descriptor);
}
static void services_init(void) {
    uint16_t map, info, service, characteristic;
    uint16_t map_size; const uint8_t *report_map=ew_hid_descriptor(ew_mode_mouse(),&map_size);
    uint8_t information[4]={0x11,0x01,0x00,0x02}; /* HID 1.11, normally connectable */
    CHECK(add_service(0x1812,20,&hid_service));
    CHECK(add_char(hid_service,0x2A4A,4,CHAR_PROP_READ,ATTR_PERMISSION_ENCRY_READ,&info));
    CHECK(aci_gatt_update_char_value(hid_service,info,0,4,information));
    CHECK(add_char(hid_service,0x2A4B,map_size,CHAR_PROP_READ,ATTR_PERMISSION_ENCRY_READ,&map));
    CHECK(aci_gatt_update_char_value(hid_service,map,0,(uint8_t)map_size,report_map));
    CHECK(add_char(hid_service,0x2A4C,1,CHAR_PROP_WRITE_WITHOUT_RESP,ATTR_PERMISSION_ENCRY_WRITE,&control_char));
    CHECK(add_char(hid_service,0x2A4D,EW_GAMEPAD_SIZE,CHAR_PROP_READ|CHAR_PROP_NOTIFY,ATTR_PERMISSION_ENCRY_READ,&gamepad_char));
    CHECK(report_reference(gamepad_char,1));
    if (ew_mode_mouse()) {
        CHECK(add_char(hid_service,0x2A4D,EW_MOUSE_SIZE,CHAR_PROP_READ|CHAR_PROP_NOTIFY,ATTR_PERMISSION_ENCRY_READ,&mouse_char));
        CHECK(report_reference(mouse_char,2));
    }
    uint8_t initial[EW_GAMEPAD_SIZE]; ew_hid_gamepad(&ew_state,initial);
    CHECK(aci_gatt_update_char_value(hid_service,gamepad_char,0,EW_GAMEPAD_SIZE,initial));
    CHECK(add_service(0x180F,4,&battery_service));
    CHECK(add_char(battery_service,0x2A19,1,CHAR_PROP_READ|CHAR_PROP_NOTIFY,ATTR_PERMISSION_ENCRY_READ,&battery_char));
    battery_level=ew_battery_percent(ew_state.battery_mv);
    CHECK(aci_gatt_update_char_value(battery_service,battery_char,0,1,&battery_level));
    CHECK(add_service(0x180A,6,&service));
    CHECK(add_char(service,0x2A50,7,CHAR_PROP_READ,ATTR_PERMISSION_NONE,&characteristic));
    /* Same development USB identity as CDC; replace with assigned IDs for production. */
    const uint8_t pnp[7]={2,0xFE,0xCA,ew_mode_mouse() ? 0x12 : 0x13,0x40,0x00,0x03};
    CHECK(aci_gatt_update_char_value(service,characteristic,0,sizeof(pnp),pnp));
}
void APP_BLE_Init(void) {
    ew_state.ble_state=1; ew_state.ble_stage=1;
    HCI_TL_HciInitConf_t transport={0};
    transport.p_cmdbuffer=(uint8_t*)&command_buffer;
    transport.StatusNotCallBack=command_status;
    hci_init(user_event,&transport);
    UTIL_SEQ_RegTask(1U<<CFG_TASK_HCI_ASYNCH_EVT_ID,UTIL_SEQ_RFU,hci_user_evt_proc);
    SHCI_C2_Ble_Init_Cmd_Packet_t config={{{0,0,0}},
        {0,0,CFG_BLE_NUM_GATT_ATTRIBUTES,CFG_BLE_NUM_GATT_SERVICES,
        CFG_BLE_ATT_VALUE_ARRAY_SIZE,1,CFG_BLE_DATA_LENGTH_EXTENSION,
        CFG_BLE_PREPARE_WRITE_LIST_SIZE,CFG_BLE_MBLOCK_COUNT,CFG_BLE_MAX_ATT_MTU,
        CFG_BLE_PERIPHERAL_SCA,CFG_BLE_CENTRAL_SCA,CFG_BLE_LS_SOURCE,
        CFG_BLE_MAX_CONN_EVENT_LENGTH,CFG_BLE_HSE_STARTUP_TIME,CFG_BLE_VITERBI_MODE,
        CFG_BLE_OPTIONS,0,CFG_BLE_MAX_COC_INITIATOR_NBR,CFG_BLE_MIN_TX_POWER,
        CFG_BLE_MAX_TX_POWER,CFG_BLE_RX_MODEL_CONFIG,CFG_BLE_MAX_ADV_SET_NBR,
        CFG_BLE_MAX_ADV_DATA_LEN,CFG_BLE_TX_PATH_COMPENS,CFG_BLE_RX_PATH_COMPENS,
        CFG_BLE_CORE_VERSION,CFG_BLE_OPTIONS_EXT,CFG_BLE_MAX_ADD_EATT_BEARERS,0,0}};
    CHECK(SHCI_C2_BLE_Init(&config));
    ew_state.ble_stage=2;
    CHECK(hci_reset());
    const uint8_t events[8]={0x90,0x80,0,0,0,0x80,0,0x20};
    CHECK(hci_set_event_mask(events));
    uint32_t udn=LL_FLASH_GetUDN(), company=LL_FLASH_GetSTCompanyID();
    uint8_t address[6]={(uint8_t)udn,(uint8_t)(udn>>8),(uint8_t)LL_FLASH_GetDeviceID(),
        (uint8_t)company,(uint8_t)(company>>8),(uint8_t)(company>>16)};
    CHECK(aci_hal_write_config_data(CONFIG_DATA_PUBLIC_ADDRESS_OFFSET,6,address));
    if (!ew_mode_mouse()) {
        /* Separate Windows GATT/HID cache identity for the gamepad-only layout. */
        address[0]^=0x80; address[5]|=0xC0;
        /* The CPU2 full stack owns GAP: the raw HCI address command returns
         * Unknown HCI Command (0x01). Use its host-stack configuration API,
         * as in CubeWB's static-random-address examples. */
        CHECK(aci_hal_write_config_data(CONFIG_DATA_RANDOM_ADDRESS_OFFSET,
            CONFIG_DATA_RANDOM_ADDRESS_LEN,address));
    }
    CHECK(aci_hal_set_tx_power_level(1,CFG_TX_POWER));
    CHECK(aci_gatt_init());
    uint16_t gap,name,appearance;
    ew_state.ble_stage=3;
    CHECK(aci_gap_init(GAP_PERIPHERAL_ROLE,0,sizeof(EW_BLE_NAME)-1,&gap,&name,&appearance));
    CHECK(aci_gatt_update_char_value(gap,name,0,sizeof(EW_BLE_NAME)-1,(const uint8_t*)EW_BLE_NAME));
    const uint8_t appearance_value[2]={0xC4,0x03}; /* HID Gamepad */
    CHECK(aci_gatt_update_char_value(gap,appearance,0,2,appearance_value));
    const uint8_t preferred[8]={12,0,24,0,0,0,0xF4,0x01}; /* 15..30 ms, 5 s */
    CHECK(aci_gatt_update_char_value(gap,appearance+2,0,8,preferred));
    CHECK(aci_gap_set_io_capability(3)); /* NoInputNoOutput / Just Works */
    CHECK(aci_gap_set_authentication_requirement(1,0,1,0,16,16,0,0,
        ew_mode_mouse() ? GAP_PUBLIC_ADDR : GAP_STATIC_RANDOM_ADDR));
    ew_state.ble_stage=4;
    services_init();
    if (ew_state.ble_state==4) return;
    reset_session(); ready=true; advertising_needed=true;
    ew_state.ble_stage=5;
}
static void advertise(void) {
    const uint8_t name[]={AD_TYPE_COMPLETE_LOCAL_NAME,'E','W',' ','C','o','n','t','r','o','l','l','e','r',' ','O','n','e'};
    const uint8_t services[]={0x03,0x12,0x18};
    const uint8_t scan_response[31]={0};
    _Static_assert(sizeof(name)+sizeof(services)+2+6<=31,"Legacy advertising exceeds 31 bytes");
    CHECK(hci_le_set_scan_response_data(0,scan_response));
    CHECK(aci_gap_set_discoverable(ADV_IND,0x80,0xA0,ew_mode_mouse() ? GAP_PUBLIC_ADDR : GAP_STATIC_RANDOM_ADDR,NO_WHITE_LIST_USE,
        sizeof(name),name,sizeof(services),services,0,0));
    advertising_needed=false; ew_state.ble_state=2; ew_state.ble_error=0;
}
void ew_ble_task(void) {
    if (!ew_mode_ble()) return;
    uint32_t now=HAL_GetTick();
    if (!ready) {
        if (!ew_state.ble_state && now>5000) ew_state.ble_state=5;
        return;
    }
    if (advertising_needed && ew_state.ble_state!=4) advertise();
    if (ew_due(now,battery_at)) {
        battery_at=now+1000;
        uint8_t value=ew_battery_percent(ew_state.battery_mv);
        if (ew_state.adc_valid && value!=battery_level &&
            !aci_gatt_update_char_value(battery_service,battery_char,0,1,&value)) battery_level=value;
    }
    if (store_database) { store_database=false; (void)aci_gatt_store_db(); }
    if (connection==NO_CONNECTION) return;
    if (ew_due(now,link_check_at)) {
        link_check_at=now+1000;
        uint8_t mode=0,level=0;
        uint8_t result=aci_gap_get_security_level(connection,&mode,&level);
        if (!result) {
            ew_state.ble_encrypted=mode==1 && level>=2;
            restore_subscriptions=ew_state.ble_encrypted!=0;
        } else ew_state.ble_error=result;
    }
    if (rebond_needed) {
        rebond_needed=false;
        uint8_t result=aci_gap_allow_rebond(connection);
        if (result) ew_state.ble_error=result;
    }
    if (security_needed && ew_due(now,security_at)) {
        security_needed=false;
        if (!ew_state.ble_encrypted) {
            uint8_t result=aci_gap_peripheral_security_req(connection);
            if (result) ew_state.ble_error=result;
        }
    }
    if (!ew_state.ble_encrypted || suspended) { ew_hid_motion_reset(&motion); return; }
    if (restore_subscriptions) {
        restore_subscriptions=false;
        /* The stack may restore bonded CCCDs without an attribute-write event. */
        for (unsigned i=0;i<(ew_mode_mouse() ? 2u : 1u);++i) {
            uint8_t value[2]={0}; uint16_t length=0, returned=0;
            uint8_t result=aci_gatt_read_handle_value((i ? mouse_char : gamepad_char)+2,0,2,&length,&returned,value);
            if (!result && returned==2) {
                if (value[0]&1) ew_state.ble_subscribed|=(uint8_t)(1U<<i);
                else ew_state.ble_subscribed&=(uint8_t)~(1U<<i);
            }
        }
    }
    ew_state_t input=ew_state; input.buttons=ew_mode_buttons(input.buttons);
    if (ew_state.ble_subscribed&(ew_mode_mouse() ? 2 : 1)) ew_hid_motion_update(&motion,&input);
    else ew_hid_motion_reset(&motion);
    if (ew_mode==EW_MODE_BLE_COMBO && (ew_state.ble_subscribed&2))
        ew_hid_gyro_mouse(&motion,&input,now);
    if (!ew_due(now,next_report)) return;
    next_report=now+10;
    uint8_t report[EW_GAMEPAD_SIZE];
    if (ew_mode_mouse()) ew_hid_gamepad(&input,report);
    else ew_hid_gamepad_stick(&motion,&input,now,report);
    if ((ew_state.ble_subscribed&1) && (memcmp(report,last_gamepad,EW_GAMEPAD_SIZE) || (uint32_t)(now-gamepad_at)>=100)) {
        uint8_t result=aci_gatt_update_char_value(hid_service,gamepad_char,0,EW_GAMEPAD_SIZE,report);
        if (!result) { memcpy(last_gamepad,report,EW_GAMEPAD_SIZE); gamepad_at=now; ++ew_state.ble_reports; }
        else ew_state.ble_error=result;
    }
    if (!ew_mode_mouse()) return;
    /* Extra side-button clicks apply only to the normal BLE combo profile. */
    ew_hid_ble_mouse(&motion,&input,report);
    if ((ew_state.ble_subscribed&2) && (report[0]!=last_mouse_buttons || report[1] || report[2] || report[3] || report[4] || report[5])) {
        uint8_t result=aci_gatt_update_char_value(hid_service,mouse_char,0,EW_MOUSE_SIZE,report);
        if (!result) { ew_hid_mouse_sent(&motion,report); last_mouse_buttons=report[0]; ++ew_state.ble_reports; }
        else ew_state.ble_error=result;
    }
}
