// fdc1004.h
#pragma once

#include "mbed.h"

// link to datasheet:
// https://www.ti.com/lit/ds/symlink/fdc1004.pdf?ts=1761293574973&ref_url=https%253A%252F%252F 

// FDC1004 I2C adres (8-bit: 7-bit 0x50 << 1)
#define FDC1004_I2C_ADDR   (0x50 << 1)

class FDC1004 {
public:
    // capdac_value: aantal CAPDAC stappen (0..31), 1 stap = 3.125 pF
    FDC1004(I2C &i2c, uint8_t capdac_value = 3);

    // Initialiseert de meting (CONF_MEAS1 + FDC_CONF)
    bool init();

    // 24-bit raw measurement (twos-complement, left-justified)
    bool read_raw(uint32_t &raw);

    // Direct in pF
    bool read_pf(double &c_pf);

    uint16_t device_id() const { return _device_id; }
    uint16_t manufacturer_id() const { return _man_id; }

private:
    I2C &_i2c;
    uint8_t _capdac;
    uint16_t _device_id;
    uint16_t _man_id;

    bool write16(uint8_t reg, uint16_t value);
    bool read16(uint8_t reg, uint16_t &value);
};
