#include "ew_sensors.h"
static int16_t be16(const uint8_t *p) { return (int16_t)((uint16_t)p[0] << 8 | p[1]); }
void ew_imu_task(ew_imu_t *imu, ew_state_t *s, uint32_t now, ew_read_fn read, ew_write_fn write) {
    /* Wiring note 0xD8 is inconsistent with the datasheet. Probe only legal addresses. */
    uint8_t addr = s->imu_address;
    static const uint8_t setup[][2] = {
        {0x20, 0x69}, /* +/-250 dps, 100 Hz */
        {0x21, 0x69}, /* +/-2g, 100 Hz */
        {0x06, 0x3F}, /* both interrupts latched, push-pull, active high */
        {0x2B, 0x08}, {0x2D, 0x08}, /* data ready to both outputs */
        {0x1F, 0x0F}  /* accel + gyro low noise, last write before settling */
    };
    uint8_t data[14];
    if (!ew_due(now, imu->next)) return;
    imu->next = now + 1;
    if (imu->phase == 0) {
        addr = 0x68;
        if (!read(addr, 0x75, &s->imu_id, 1) || s->imu_id != 0x67) {
            addr = 0x69;
            if (!read(addr, 0x75, &s->imu_id, 1) || s->imu_id != 0x67) goto failed;
        }
        s->imu_address = addr;
        if (!write(addr, 0x02, 0x10)) goto failed;
        imu->phase = 1; imu->next = now + 10;
    } else if (imu->phase <= sizeof(setup)/sizeof(setup[0])) {
        unsigned i = imu->phase - 1;
        if (!write(addr, setup[i][0], setup[i][1])) goto failed;
        if (++imu->phase == 7) { imu->next = now + 50; imu->sampled = now; }
    } else {
        imu->next = now + 10;
        if (!read(addr, 0x39, data, 1)) goto failed;
        if (!(data[0] & 1)) {
            if ((uint32_t)(now - imu->sampled) > 100) goto failed;
            return;
        }
        if (!read(addr, 0x09, data, sizeof(data))) goto failed;
        s->temperature = be16(data);
        for (unsigned i=0; i<3; ++i) { s->accel[i] = be16(data+2+2*i); s->gyro[i] = be16(data+8+2*i); }
        s->imu_valid = true; s->imu_sample_ms = imu->sampled = now;
    }
    return;
failed:
    s->imu_valid = false; ++s->imu_errors; imu->phase = 0; imu->next = now + 1000;
}

void ew_scroll_task(uint32_t *next, ew_state_t *s, uint32_t now, ew_read_fn read) {
    if (!ew_due(now, *next)) return;
    uint8_t data[2];
    s->scroll_valid = read(0x06, 0x03, data, 2);
    if (s->scroll_valid) {
        s->scroll_angle = (uint16_t)(((uint16_t)data[0] << 6) | (data[1] >> 2));
        *next = now + 10;
    } else { ++s->scroll_errors; *next = now + 1000; }
}
