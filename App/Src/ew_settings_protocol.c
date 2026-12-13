#include "ew_settings_protocol.h"
#include "ew_profiles.h"
#include "ew_mode.h"
#include "ew_app.h"
#include <stdio.h>
#include <string.h>

size_t ew_settings_command(uint32_t id, unsigned count, char **w, char *out, size_t capacity) {
    if (strcmp(w[1],"SETTINGS")) return 0;
    const char *error=NULL; uint32_t offset=0, value=0; unsigned bad=0;
    if (ew_mode!=EW_MODE_DIAGNOSTIC) error="diagnostic_required";
    else if (count==3 && !strcmp(w[2],"STATUS")) {
        return (size_t)snprintf(out,capacity,"{\"type\":\"settings\",\"v\":1,\"id\":%lu,\"ok\":true,\"schema\":2,\"migrated\":%s,\"words\":%u,\"generation\":%lu,\"persisted\":%s,\"editing\":%s,\"ble_keys_persisted\":%s,\"ble_keys_ready\":%s,\"saved_crc\":%lu,\"edit_crc\":%lu,\"active_slot\":%u,\"restart_required\":%s}\n",
            (unsigned long)id,ew_settings_migrated ? "true" : "false",EW_SETTINGS_WORDS,(unsigned long)ew_settings_generation,
            ew_settings_persisted ? "true" : "false",ew_settings_editing ? "true" : "false",
            ew_ble_keys_persisted ? "true" : "false",ew_ble_keys_ready ? "true" : "false",
            (unsigned long)ew_settings_crc(&ew_settings_saved),(unsigned long)(ew_settings_editing ? ew_settings_crc(&ew_settings_edit) : 0),ew_profile_slot,
            memcmp(&ew_settings_live,&ew_settings_saved,sizeof(ew_settings_live)) ? "true" : "false");
    } else if (count==3 && !strcmp(w[2],"BEGIN")) {
        if (ew_settings_editing) error="edit_in_progress"; else ew_settings_begin();
    } else if (count==3 && !strcmp(w[2],"ABORT")) ew_settings_cancel();
    else if (count==6 && !strcmp(w[2],"GET") && ew_u32(w[4],&offset) && ew_u32(w[5],&value)) {
        const ew_settings_t *s=!strcmp(w[3],"LIVE") ? &ew_settings_live : !strcmp(w[3],"SAVED") ? &ew_settings_saved : !strcmp(w[3],"EDIT") && ew_settings_editing ? &ew_settings_edit : NULL;
        if (!s || value<1 || value>16 || offset>=EW_SETTINGS_WORDS || value>EW_SETTINGS_WORDS-offset) error="settings_range_or_view";
        else {
            size_t n=(size_t)snprintf(out,capacity,"{\"type\":\"settings_data\",\"v\":1,\"id\":%lu,\"ok\":true,\"offset\":%lu,\"data\":[",(unsigned long)id,(unsigned long)offset);
            for (unsigned i=0;i<value;++i) n+=(size_t)snprintf(out+n,capacity-n,"%s%lu",i ? "," : "",(unsigned long)s->word[offset+i]);
            n+=(size_t)snprintf(out+n,capacity-n,"]}\n"); return n;
        }
    } else if (!ew_settings_editing) error="begin_required";
    else if (count==5 && !strcmp(w[2],"SET") && ew_u32(w[3],&offset) && ew_u32(w[4],&value)) {
        if (offset>=EW_SETTINGS_WORDS) error="settings_range"; else ew_settings_edit.word[offset]=value;
    } else if (count==3 && !strcmp(w[2],"DEFAULTS")) ew_settings_defaults(&ew_settings_edit);
    else if (count==3 && !strcmp(w[2],"CAPTURE_STRAIN")) {
        if (!ew_state.adc_valid || !ew_state.strain_ready || !ew_state.strain_tared) error="calibration_unavailable";
        else {
            ew_settings_edit.word[18]=(uint32_t)ew_state.strain_zero;
            ew_settings_edit.word[19]=(uint32_t)ew_state.strain_scale;
            ew_settings_edit.word[20]=1u|(ew_state.strain_calibrated ? 2u : 0u);
        }
    } else if (count==3 && !strcmp(w[2],"VALIDATE")) {
        if (!ew_settings_validate(&ew_settings_edit,&bad)) error="settings_invalid";
    } else if (count==4 && !strcmp(w[2],"SAVE") && ew_u32(w[3],&value)) {
        if (!ew_settings_validate(&ew_settings_edit,&bad)) error="settings_invalid";
        else if (value!=ew_settings_crc(&ew_settings_edit)) error="crc_mismatch";
        else { ew_haptic_stop(); if (!ew_settings_save(&ew_settings_flash,value)) error="flash_unavailable_or_failed"; }
    } else error="settings_command_or_range";
    return (size_t)snprintf(out,capacity,"{\"type\":\"reply\",\"v\":1,\"id\":%lu,\"ok\":%s,\"result\":\"%s\",\"bad_word\":%u}\n",
        (unsigned long)id,error ? "false" : "true",error ? error : "ok",bad);
}
