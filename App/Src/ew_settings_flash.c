#include "ew_profiles.h"
#include "ew_mode.h"
#include "main.h"
#include "hw_conf.h"
#include <string.h>

static volatile bool reading, ecc_error;
bool ew_settings_ecc_nmi(void) {
    /* A torn doubleword may have invalid ECC. Only recover reads explicitly
     * issued by the settings reader; other NMI causes retain fatal handling. */
    if (!reading || !(FLASH->ECCR&FLASH_ECCR_ECCD)) return false;
    uint32_t address=FLASH_BASE+((FLASH->ECCR&FLASH_ECCR_ADDR_ECC)<<3);
    if (address<EW_SETTINGS_BASE || address>=EW_SETTINGS_BASE+2*EW_SETTINGS_BANK_SIZE) return false;
    ecc_error=true; __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ECCD); return true;
}
static bool read_flash(uint32_t offset, void *data, size_t size) {
    if (offset>2*EW_SETTINGS_BANK_SIZE || size>2*EW_SETTINGS_BANK_SIZE-offset) return false;
    uint8_t *out=data; const volatile uint8_t *src=(const volatile uint8_t *)(EW_SETTINGS_BASE+offset);
    ecc_error=false; reading=true;
    for (size_t i=0;i<size;++i) out[i]=src[i];
    reading=false; return !ecc_error;
}
static bool acquire(void) {
    /* Saves are deliberately restricted to radio-off diagnostic startup.
     * Never attempt CPU2 flash arbitration in the command-response loop. */
    if (ew_mode!=EW_MODE_DIAGNOSTIC || (PWR->CR4&PWR_CR4_C2BOOT) ||
        (FLASH->SR&FLASH_SR_PESD) || HAL_HSEM_FastTake(CFG_HW_FLASH_SEMID)!=HAL_OK) return false;
    if (HAL_FLASH_Unlock()==HAL_OK) { __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_SR_ERRORS); return true; }
    HAL_HSEM_Release(CFG_HW_FLASH_SEMID,0); return false;
}
static void release(void) {
    HAL_FLASH_Lock(); HAL_HSEM_Release(CFG_HW_FLASH_SEMID,0);
}
static bool erase_flash(unsigned bank) {
    if (bank>1 || !acquire()) return false;
    FLASH_EraseInitTypeDef erase={0}; uint32_t error;
    erase.TypeErase=FLASH_TYPEERASE_PAGES;
    erase.Page=(EW_SETTINGS_BASE-FLASH_BASE+bank*EW_SETTINGS_BANK_SIZE)/FLASH_PAGE_SIZE;
    erase.NbPages=EW_SETTINGS_BANK_SIZE/FLASH_PAGE_SIZE;
    bool ok=HAL_FLASHEx_Erase(&erase,&error)==HAL_OK; release(); return ok;
}
static bool program_flash(uint32_t offset, const uint8_t data[8]) {
    if ((offset&7) || offset>2*EW_SETTINGS_BANK_SIZE-8 || !acquire()) return false;
    uint64_t value; memcpy(&value,data,8);
    bool ok=HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD,EW_SETTINGS_BASE+offset,value)==HAL_OK;
    release(); return ok;
}
static bool random_keys(uint8_t data[32]) {
    /* Run before CPU2 starts. CLK48 semaphore 5 is already owned by USB. */
    if ((PWR->CR4&PWR_CR4_C2BOOT) || HAL_HSEM_FastTake(CFG_HW_RNG_SEMID)!=HAL_OK) return false;
    uint32_t old_source=RCC->CCIPR&RCC_CCIPR_RNGSEL;
    MODIFY_REG(RCC->CCIPR,RCC_CCIPR_RNGSEL,0); /* CLK48 / 3 */
    __HAL_RCC_RNG_CLK_ENABLE(); RNG->CR=RNG_CR_RNGEN;
    bool ok=true; uint32_t previous=0, start=HAL_GetTick();
    for (unsigned i=0;i<9;++i) {
        while (!(RNG->SR&RNG_SR_DRDY) && !(RNG->SR&(RNG_SR_CECS|RNG_SR_SECS)) && (uint32_t)(HAL_GetTick()-start)<100) {}
        if (!(RNG->SR&RNG_SR_DRDY) || (RNG->SR&(RNG_SR_CECS|RNG_SR_SECS|RNG_SR_CEIS|RNG_SR_SEIS))) { ok=false; break; }
        uint32_t word=RNG->DR;
        if (i && (word==previous || !word)) { ok=false; break; }
        if (i) memcpy(data+(i-1)*4,&word,4); /* discard first word */
        previous=word;
    }
    RNG->CR=0; __HAL_RCC_RNG_CLK_DISABLE(); MODIFY_REG(RCC->CCIPR,RCC_CCIPR_RNGSEL,old_source);
    HAL_HSEM_Release(CFG_HW_RNG_SEMID,0);
    if (!ok) memset(data,0,32);
    return ok;
}
const ew_settings_io_t ew_settings_flash={read_flash,erase_flash,program_flash,random_keys};
