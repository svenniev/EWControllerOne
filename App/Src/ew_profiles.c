#include "ew_profiles.h"
#include <string.h>

ew_settings_t ew_settings_live, ew_settings_saved, ew_settings_edit;
bool ew_settings_editing, ew_settings_persisted;
uint32_t ew_settings_generation;
static int current_bank=-1;
bool ew_settings_migrated;
typedef char ew_settings_must_not_overlap_keys[(24+EW_SETTINGS_BYTES<=4096) ? 1 : -1];
uint8_t ew_ble_master_keys[32];
bool ew_ble_keys_ready, ew_ble_keys_persisted;
#define KEY_OFFSET 4096u
static uint32_t get32(const uint8_t *p) {
    return p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);
}
static void put32(uint8_t *p, uint32_t n) {
    for (unsigned i=0;i<4;++i) p[i]=(uint8_t)(n>>(8*i));
}
static uint32_t crc_byte(uint32_t crc, uint8_t b) {
    crc^=b;
    for (unsigned i=0;i<8;++i) crc=(crc>>1)^((crc&1) ? 0xEDB88320u : 0);
    return crc;
}
uint32_t ew_crc32(const void *data, size_t size) {
    const uint8_t *p=data; uint32_t crc=UINT32_MAX;
    while (size--) crc=crc_byte(crc,*p++);
    return ~crc;
}
uint32_t ew_settings_crc(const ew_settings_t *s) {
    uint32_t crc=UINT32_MAX;
    for (unsigned i=0;i<EW_SETTINGS_WORDS;++i)
        for (unsigned b=0;b<4;++b) crc=crc_byte(crc,(uint8_t)(s->word[i]>>(8*b)));
    return ~crc;
}
const uint32_t *ew_profile(unsigned slot) {
    return ew_settings_live.word+EW_CAL_WORDS+(slot<EW_PROFILE_COUNT ? slot : 0)*EW_PROFILE_WORDS;
}
void ew_profile_name(const uint32_t *p, char name[33]) {
    for (unsigned i=0;i<32;++i) name[i]=(char)(p[EP_NAME+i/4]>>(8*(i%4)));
    name[32]=0;
}
void ew_settings_defaults(ew_settings_t *s) {
    memset(s,0,sizeof(*s));
    for (unsigned i=0;i<4;++i) { s->word[i*4+1]=2048; s->word[i*4+2]=4095; }
    s->word[16]=4095; s->word[17]=0;
    static const unsigned physical[]={1,5,9,13,14,11,7,3,2,6,15,16,0,8,12,4,10};
    s->word[EG_WIDTH]=128; s->word[EG_HEIGHT]=64; s->word[EG_ADDRESS]=0x3C;
    s->word[EG_SLEEP_SECONDS]=90; s->word[EG_BAT_LOW]=3500; s->word[EG_BAT_CRITICAL]=3300;
    s->word[EG_MOTOR_CAP]=50;
    for (unsigned slot=0;slot<2;++slot) {
        uint32_t *ir=s->word+EG_IR+slot*EW_IR_WORDS;
        ir[EI_REPEATS]=1; ir[EI_GAP_MS]=45; ir[EI_CARRIER]=38000;
    }
    s->word[EG_IR+EI_PROTOCOL]=1; s->word[EG_IR+EI_CODE]=0xE0E040BF;
    const char *name="EW Controller One";
    for (unsigned slot=0;slot<5;++slot) {
        uint32_t *p=s->word+EW_CAL_WORDS+slot*EW_PROFILE_WORDS;
        p[EP_TRANSPORT]=slot==4 ? 0 : slot<2 ? 1 : 2;
        p[EP_DEVICES]=slot==4 ? 0 : (slot==0 || slot==2) ? 3 : 1;
        p[EP_JOY_THRESHOLD]=512; p[EP_BALL_MODE]=(slot==1 || slot==3) ? 3 : 0;
        p[EP_MOUSE_GAIN]=1000; p[EP_STICK_GAIN]=32; p[EP_RELAX_MS]=60;
        p[EP_PRESSURE_THRESHOLD]=2048; p[EP_PRESSURE_HYST]=128;
        p[EP_PRESSURE_MIN_GAIN]=100; p[EP_SCROLL_DIVISOR]=64;
        p[EP_GYRO_MODE]=slot==0 ? 2 : 0; p[EP_GYRO_BUTTON]=10; p[EP_GYRO_GAIN]=12;
        p[EP_GESTURE_DPS]=100; p[EP_GESTURE_MS]=30; p[EP_GESTURE_COOLDOWN]=500;
        p[EP_PULSE_MS]=100;
        for (unsigned i=0;i<17;++i) p[EP_ACTIONS+4*physical[i]]=1u<<i;
        p[EP_ACTIONS+4*2]|=1u<<17; p[EP_ACTIONS+4*6]|=1u<<18;
        p[EP_ACTIONS+4*0]|=1u<<20; p[EP_ACTIONS+4*4]|=1u<<21;
        p[EP_ACTIONS+4*8]|=1u<<22; p[EP_ACTIONS+4*12]|=1u<<23;
        p[EP_ACTIONS+4*7+3]=1; p[EP_ACTIONS+4*3+3]=2; p[EP_ACTIONS+4*16+3]=4;
        if (slot==0) { p[EP_ACTIONS+4*14+3]=1; p[EP_ACTIONS+4*11+3]=2; }
        for (unsigned i=0;i<8;++i) p[EP_LEDS+i]=i<4 ? 0x0C000C : i==4 ? 0x0C0C00 : i==5 ? 0x00000C : i==6 ? 0x0C0000 : 0x000C00;
        for (unsigned i=0;name[i];++i) p[EP_NAME+i/4]|=(uint32_t)(uint8_t)name[i]<<(8*(i%4));
    }
}
bool ew_settings_validate(const ew_settings_t *s, unsigned *bad) {
#define REQUIRE(test,index) do { if (!(test)) { if (bad) *bad=(index); return false; } } while (0)
    for (unsigned i=0;i<4;++i) {
        const uint32_t *a=s->word+i*4;
        REQUIRE(a[0]<a[1] && a[1]<a[2] && a[2]<=4095,i*4);
        REQUIRE(a[3]<a[1]-a[0] && a[3]<a[2]-a[1],i*4+3);
    }
    REQUIRE(s->word[16]<=4095 && s->word[16]>s->word[17],16);
    REQUIRE(s->word[18]<=4095 && s->word[20]<=3 && s->word[20]!=2,18);
    /* Limit signed scale to +/-100,000,000 uN/count, matching TARE/CAL. */
    REQUIRE(s->word[19]<=100000000u || s->word[19]>=UINT32_MAX-99999999u,19);
    REQUIRE(!(s->word[20]&2) || s->word[19]!=0,19);
    for (unsigned i=21;i<EW_CAL_WORDS;++i) REQUIRE(s->word[i]==0,i);
    static const uint32_t maximum[]={2,7,EW_JOY_INTERPOLATED_WASD,2047,3,16000,256,5000,7,4095,4094,1000,1000,3,17,100,240,1000,5000,2000};
    for (unsigned slot=0;slot<5;++slot) {
        unsigned base=EW_CAL_WORDS+slot*EW_PROFILE_WORDS; const uint32_t *p=s->word+base;
        for (unsigned i=0;i<20;++i) REQUIRE(p[i]<=maximum[i],base+i);
        REQUIRE(p[EP_TRANSPORT]==0 ? p[EP_DEVICES]==0 : p[EP_DEVICES]!=0,base+1);
        const unsigned positive[]={3,5,6,7,9,11,12,15,16,17,18,19};
        for (unsigned i=0;i<sizeof(positive)/sizeof(positive[0]);++i) REQUIRE(p[positive[i]]>0,base+positive[i]);
        REQUIRE(p[EP_PULSE_MS]>=20 && p[EP_GESTURE_COOLDOWN]>=p[EP_PULSE_MS],base+19);
        REQUIRE(p[EP_PRESSURE_HYST]<p[EP_PRESSURE_THRESHOLD],base+10);
        for (unsigned i=20;i<32;++i) REQUIRE(p[i]==0,base+i);
        for (unsigned i=0;i<EW_ACTION_COUNT;++i) {
            unsigned o=EP_ACTIONS+4*i;
            REQUIRE(!(p[o]&(1u<<19)),base+o);
            uint32_t key=p[o+1];
            REQUIRE(key==0 || (key>=4 && key<=0xA4) || (key>=0xB0 && key<=0xDD) || (key>=0xE0 && key<=0xE7),base+o+1);
            REQUIRE(p[o+2]<=255 && p[o+3]<=7,base+o+2);
        }
        for (unsigned i=0;i<8;++i) REQUIRE(p[EP_LEDS+i]<=0xFFFFFF,base+EP_LEDS+i);
        char name[33]; ew_profile_name(p,name); bool end=false;
        REQUIRE(name[0]!=0,base+EP_NAME);
        for (unsigned i=0;i<32;++i) {
            if (!name[i]) end=true;
            REQUIRE(end ? name[i]==0 : i<19 && name[i]>=32 && name[i]<=126,base+EP_NAME+i/4);
        }
        for (unsigned i=136;i<160;++i) REQUIRE(p[i]==0,base+i);
    }
    REQUIRE(s->word[EG_OLED]<=4,EG_OLED);
    REQUIRE(s->word[EG_WIDTH]==128,EG_WIDTH);
    REQUIRE(s->word[EG_HEIGHT]==32 || s->word[EG_HEIGHT]==64,EG_HEIGHT);
    REQUIRE(s->word[EG_OLED]!=3 || s->word[EG_HEIGHT]==64,EG_HEIGHT);
    REQUIRE(s->word[EG_OLED]!=4 || s->word[EG_HEIGHT]==32,EG_HEIGHT);
    REQUIRE(s->word[EG_ADDRESS]==0x3C || s->word[EG_ADDRESS]==0x3D,EG_ADDRESS);
    REQUIRE(s->word[EG_SLEEP_SECONDS]<=86400,EG_SLEEP_SECONDS); /* zero disables */
    REQUIRE(s->word[EG_BAT_CRITICAL]>=2800 && s->word[EG_BAT_LOW]<=4200 &&
            s->word[EG_BAT_CRITICAL]<s->word[EG_BAT_LOW],EG_BAT_LOW);
    REQUIRE(s->word[EG_MOTOR_CAP]<=100,EG_MOTOR_CAP); /* zero disables motors */
    for (unsigned i=EG_RESERVED;i<EG_IR;++i) REQUIRE(!s->word[i],i);
    for (unsigned slot=0;slot<2;++slot) {
        unsigned b=EG_IR+slot*EW_IR_WORDS; const uint32_t *ir=s->word+b;
        REQUIRE(ir[EI_PROTOCOL]<=3,b);
        REQUIRE(ir[EI_REPEATS]>=1 && ir[EI_REPEATS]<=4,b+EI_REPEATS);
        REQUIRE(ir[EI_GAP_MS]>=20 && ir[EI_GAP_MS]<=500,b+EI_GAP_MS);
        REQUIRE(ir[EI_CARRIER]>=30000 && ir[EI_CARRIER]<=56000,b+EI_CARRIER);
        unsigned n=ir[EI_LENGTH]; REQUIRE(n<=63,b+EI_LENGTH);
        REQUIRE(ir[EI_PROTOCOL]==3 ? n && (n&1) : !n,b+EI_LENGTH);
        REQUIRE(!ir[6] && !ir[7],b+6); uint32_t total=0;
        for (unsigned i=0;i<64;++i) {
            uint32_t pulse=ir[EI_PULSES+i];
            REQUIRE(i<n ? pulse>=100 && pulse<=20000 : !pulse,b+EI_PULSES+i);
            total+=pulse;
        }
        REQUIRE(total<=200000,b+EI_LENGTH);
    }
    return true;
#undef REQUIRE
}
/* Each bank has a 24-byte header, payload, unused space and a final 8-byte
 * commit. Write the inactive bank and commit last; never erase the old bank. */
static bool read_bank(const ew_settings_io_t *io, unsigned bank, ew_settings_t *s, uint32_t *generation, uint8_t keys[32], bool *has_keys, bool *migrated) {
    uint8_t h[24], commit[8], data[8]; uint32_t base=bank*EW_SETTINGS_BANK_SIZE;
    if (!io || !io->read(base,h,24) || !io->read(base+EW_SETTINGS_BANK_SIZE-8,commit,8)) return false;
    if ((get32(h)!=0x45575034 && get32(h)!=0x45575035) || !((get32(h+4)==1 && get32(h+8)==EW_LEGACY_WORDS*4) ||
        (get32(h+4)==EW_SETTINGS_SCHEMA && get32(h+8)==EW_SETTINGS_BYTES)) ||
        get32(h+20)!=ew_crc32(h,20) || get32(commit)!=0x434F4D54 || get32(commit+4)!=~get32(h+12)) return false;
    ew_settings_defaults(s); uint32_t payload_crc=UINT32_MAX;
    for (unsigned i=0;i<get32(h+8)/4;i+=2) {
        if (!io->read(base+24+i*4,data,8)) return false;
        s->word[i]=get32(data); s->word[i+1]=get32(data+4);
        for (unsigned j=0;j<8;++j) payload_crc=crc_byte(payload_crc,data[j]);
    }
    *generation=get32(h+12); *has_keys=false;
    if (get32(h)==0x45575035) {
        uint8_t record[48];
        if (!io->read(base+KEY_OFFSET,record,sizeof(record)) || get32(record)!=0x4B455931 ||
            get32(record+4)!=1 || get32(record+40)!=ew_crc32(record,40) || get32(record+44)!=0) return false;
        memcpy(keys,record+8,32); *has_keys=true;
    }
    *migrated=get32(h+4)!=EW_SETTINGS_SCHEMA;
    return ~payload_crc==get32(h+16) && ew_settings_validate(s,NULL);
}
void ew_settings_load(const ew_settings_io_t *io) {
    ew_settings_defaults(&ew_settings_saved); current_bank=-1; ew_settings_generation=0; ew_settings_migrated=false;
    memset(ew_ble_master_keys,0,sizeof(ew_ble_master_keys)); ew_ble_keys_ready=ew_ble_keys_persisted=false;
    for (unsigned bank=0;bank<2;++bank) {
        uint32_t generation; uint8_t keys[32]; bool has_keys, migrated;
        if (read_bank(io,bank,&ew_settings_edit,&generation,keys,&has_keys,&migrated) &&
            (current_bank<0 || (generation-ew_settings_generation!=0 && generation-ew_settings_generation<0x80000000u))) {
            ew_settings_migrated=migrated; ew_settings_saved=ew_settings_edit; current_bank=(int)bank; ew_settings_generation=generation;
            ew_ble_keys_ready=ew_ble_keys_persisted=has_keys;
            if (has_keys) memcpy(ew_ble_master_keys,keys,32);
        }
    }
    if (!ew_ble_keys_ready && io && io->random) ew_ble_keys_ready=io->random(ew_ble_master_keys);
    ew_settings_persisted=current_bank>=0; ew_settings_live=ew_settings_saved; ew_settings_cancel();
}
void ew_settings_begin(void) { ew_settings_edit=ew_settings_saved; ew_settings_editing=true; }
void ew_settings_cancel(void) { memset(&ew_settings_edit,0,sizeof(ew_settings_edit)); ew_settings_editing=false; }
bool ew_settings_save(const ew_settings_io_t *io, uint32_t expected_crc) {
    if (!ew_settings_editing || !ew_settings_validate(&ew_settings_edit,NULL) || expected_crc!=ew_settings_crc(&ew_settings_edit) || !io || !ew_ble_keys_ready) return false;
    if (ew_settings_persisted && !ew_settings_migrated && ew_ble_keys_persisted && !memcmp(&ew_settings_saved,&ew_settings_edit,sizeof(ew_settings_saved))) { ew_settings_cancel(); return true; }
    unsigned bank=current_bank==0 ? 1 : 0; uint32_t base=bank*EW_SETTINGS_BANK_SIZE, generation=ew_settings_generation+1;
    uint8_t h[24], data[8], verify[8];
    put32(h,0x45575035); put32(h+4,EW_SETTINGS_SCHEMA); put32(h+8,EW_SETTINGS_BYTES);
    put32(h+12,generation); put32(h+16,expected_crc); put32(h+20,ew_crc32(h,20));
    if (!io->erase(bank)) return false;
    for (unsigned off=0;off<24+EW_SETTINGS_BYTES;off+=8) {
        if (off<24) memcpy(data,h+off,8);
        else { unsigned i=(off-24)/4; put32(data,ew_settings_edit.word[i]); put32(data+4,ew_settings_edit.word[i+1]); }
        if (!io->program(base+off,data) || !io->read(base+off,verify,8) || memcmp(data,verify,8)) return false;
    }
    uint8_t keys[48]={0}; put32(keys,0x4B455931); put32(keys+4,1);
    memcpy(keys+8,ew_ble_master_keys,32); put32(keys+40,ew_crc32(keys,40));
    for (unsigned off=0;off<sizeof(keys);off+=8)
        if (!io->program(base+KEY_OFFSET+off,keys+off) || !io->read(base+KEY_OFFSET+off,verify,8) || memcmp(keys+off,verify,8)) return false;
    put32(data,0x434F4D54); put32(data+4,~generation);
    if (!io->program(base+EW_SETTINGS_BANK_SIZE-8,data) ||
        !io->read(base+EW_SETTINGS_BANK_SIZE-8,verify,8) || memcmp(data,verify,8)) return false;
    ew_settings_saved=ew_settings_edit; ew_settings_generation=generation; current_bank=(int)bank;
    ew_settings_persisted=true; ew_settings_migrated=false; ew_ble_keys_persisted=true; ew_settings_cancel(); return true; /* Live changes only at reset. */
}
uint16_t ew_calibrated_axis(unsigned channel, uint16_t raw) {
    const uint32_t *a=ew_settings_live.word+(channel<4 ? channel : 0)*4;
    if (raw<=a[0]) return 0;
    if (raw>=a[2]) return 4095;
    if (raw<a[1]-a[3]) return (uint16_t)(((raw-a[0])*2048)/(a[1]-a[3]-a[0]));
    if (raw>a[1]+a[3]) return (uint16_t)(2048+((raw-a[1]-a[3])*2047)/(a[2]-a[1]-a[3]));
    return 2048;
}
uint16_t ew_calibrated_pressure(uint16_t raw) {
    uint32_t zero=ew_settings_live.word[16], full=ew_settings_live.word[17];
    if (raw>=zero) return 0;
    if (raw<=full) return 4095;
    return (uint16_t)((zero-raw)*4095/(zero-full));
}
void ew_profile_identity(unsigned slot, const uint32_t uid[3], uint8_t address[6]) {
    /* Stable random address depends on MCU, slot, name and HID layout, not
     * mapping/calibration edits. Names alone do not isolate host caches. */
    uint8_t seed[52]={0}; const uint32_t *p=ew_profile(slot);
    for (unsigned i=0;i<3;++i) put32(seed+4*i,uid[i]);
    put32(seed+12,slot); put32(seed+16,p[EP_DEVICES]|0x140000);
    for (unsigned i=0;i<8;++i) put32(seed+20+4*i,p[EP_NAME+i]);
    uint64_t hash=UINT64_C(14695981039346656037);
    for (unsigned i=0;i<sizeof(seed);++i) { hash^=seed[i]; hash*=UINT64_C(1099511628211); }
    for (unsigned i=0;i<6;++i) address[i]=(uint8_t)(hash>>(8*i));
    address[5]|=0xC0;
}
