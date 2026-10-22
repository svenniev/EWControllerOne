#include "main.h"
#include "ew_app.h"
#include "hw_conf.h"
#include "tusb.h"
#include <string.h>
#include <stdio.h>

/* TinyUSB example VID/PID: development only, replace with assigned IDs for distribution. */
#ifndef EW_USB_VID
#define EW_USB_VID 0xCAFE
#endif
#ifndef EW_USB_PID
#define EW_USB_PID 0x4011
#endif
static const tusb_desc_device_t device = {
    .bLength = sizeof(tusb_desc_device_t), .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200, .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON, .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = 64, .idVendor = EW_USB_VID, .idProduct = EW_USB_PID,
    .bcdDevice = 0x0100, .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 3,
    .bNumConfigurations = 1
};
static const uint8_t config[] = {
    TUD_CONFIG_DESCRIPTOR(1, 2, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN, 0, 100),
    TUD_CDC_DESCRIPTOR(0, 4, 0x81, 8, 0x02, 0x82, 64)
};
const uint8_t *tud_descriptor_device_cb(void) { return (const uint8_t *)&device; }
const uint8_t *tud_descriptor_configuration_cb(uint8_t index) { (void)index; return config; }
const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    static uint16_t result[64];
    static char serial[25];
    const char *s;
    (void)langid;
    if (!index) { result[0] = (TUSB_DESC_STRING << 8) | 4; result[1] = 0x0409; return result; }
    switch (index) {
    case 1: s = "EIKONAL.WORKS"; break;
    case 2: s = "Controller One Bring-up"; break;
    case 3:
        snprintf(serial, sizeof(serial), "%08lX%08lX%08lX", (unsigned long)HAL_GetUIDw0(),
                 (unsigned long)HAL_GetUIDw1(), (unsigned long)HAL_GetUIDw2());
        s = serial; break;
    case 4: s = "Diagnostics CDC"; break;
    default: return NULL;
    }
    size_t n = strlen(s);
    if (n > 63) n = 63;
    for (size_t i = 0; i < n; ++i) result[i+1] = (uint8_t)s[i];
    result[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2*n+2)); return result;
}
void ew_usb_claim_clock(void) {
    /* AN5289: CPU2's RNG shares CLK48. Hold Sem5 for the lifetime of USB,
     * starting before clock configuration and before CPU2 is booted. */
    while (HAL_HSEM_FastTake(CFG_HW_CLK48_CONFIG_SEMID) != HAL_OK) {}
}
void ew_usb_init(void) {
    GPIO_InitTypeDef gpio = {0};
    __HAL_RCC_GPIOA_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_11 | GPIO_PIN_12;
    gpio.Mode = GPIO_MODE_INPUT; gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);
    HAL_PWREx_EnableVddUSB();
    __HAL_RCC_USB_CLK_ENABLE();
    HAL_NVIC_SetPriority(USB_HP_IRQn, 2, 0);
    HAL_NVIC_SetPriority(USB_LP_IRQn, 2, 0);
    if (!tud_init(0)) Error_Handler();
}
