#include "ew_profiles.h"
#include <string.h>
#include <assert.h>
uint8_t test_flash[2*EW_SETTINGS_BANK_SIZE];
int test_fail_after=-1;
unsigned test_erases;
static bool read_mock(uint32_t offset, void *data, size_t size) {
    assert(offset+size<=sizeof(test_flash)); memcpy(data,test_flash+offset,size); return true;
}
static bool erase_mock(unsigned bank) {
    assert(bank<2); ++test_erases;
    if (test_fail_after==0) return false;
    if (test_fail_after>0) --test_fail_after;
    memset(test_flash+bank*EW_SETTINGS_BANK_SIZE,255,EW_SETTINGS_BANK_SIZE); return true;
}
static bool program_mock(uint32_t offset, const uint8_t data[8]) {
    assert(!(offset&7) && offset+8<=sizeof(test_flash));
    if (test_fail_after==0) { /* power loss halfway through a doubleword */
        memcpy(test_flash+offset,data,4); return false;
    }
    if (test_fail_after>0) --test_fail_after;
    for (unsigned i=0;i<8;++i) { assert(test_flash[offset+i]==255); test_flash[offset+i]=data[i]; }
    return true;
}
static bool random_mock(uint8_t data[32]) {
    for (unsigned i=0;i<32;++i) data[i]=(uint8_t)(i+42);
    return true;
}
const ew_settings_io_t ew_settings_flash={read_mock,erase_mock,program_mock,random_mock};
