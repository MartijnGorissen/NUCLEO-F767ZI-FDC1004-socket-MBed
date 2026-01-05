// fdc1004.cpp
#include "fdc1004.h"
#include <cmath>

// Registers
static const uint8_t MEAS1_MSB   = 0x00;
static const uint8_t MEAS1_LSB   = 0x01;
static const uint8_t CONF_MEAS1  = 0x08;
static const uint8_t FDC_CONF    = 0x0C;
static const uint8_t MAN_ID      = 0xFE;
static const uint8_t DEVICE_ID   = 0xFF;

FDC1004::FDC1004(I2C &i2c, uint8_t capdac_value)
    : _i2c(i2c),
      _capdac(capdac_value),
      _device_id(0),
      _man_id(0)
{
}

bool FDC1004::write16(uint8_t reg, uint16_t value)
{
    char buf[3];
    buf[0] = static_cast<char>(reg);
    buf[1] = static_cast<char>(value >> 8);
    buf[2] = static_cast<char>(value & 0xFF);

    // Mbed: 0 = succes
    int ret = _i2c.write(FDC1004_I2C_ADDR, buf, 3);
    return (ret == 0);
}

bool FDC1004::read16(uint8_t reg, uint16_t &value)
{
    char regbuf = static_cast<char>(reg);
    char buf[2];

    if (_i2c.write(FDC1004_I2C_ADDR, &regbuf, 1) != 0) {
        return false;
    }
    if (_i2c.read(FDC1004_I2C_ADDR, buf, 2) != 0) {
        return false;
    }

    value = (static_cast<uint16_t>(buf[0]) << 8) |
            static_cast<uint8_t>(buf[1]);
    return true;
}

bool FDC1004::init()
{
    // IDs lezen (niet verplicht, maar handig voor debug)
    if (!read16(DEVICE_ID, _device_id)) {
        return false;
    }
    if (!read16(MAN_ID, _man_id)) {
        return false;
    }

    // Measurement 1 configureren: (datasheet tabel 6-4)
    // Bits 15:13 -> kanaal (CIN1 = 0b000)
    // Bits 12:10 -> CAPDAC enable (0b100 = klasse "connected, CAPDAC enabled")
    // Bits 9:5   -> CAPDAC value (0..31)
    uint16_t conf_meas1 = 0;
    conf_meas1 |= (0b000 << 13);                 // CIN1
    conf_meas1 |= (0b100 << 10);                 // CAPDAC enabled
    conf_meas1 |= ((_capdac & 0x1F) << 5);       // CAPDAC value

    if (!write16(CONF_MEAS1, conf_meas1))
        return false;

    // FDC_CONF (datasheet tabel 6-5):
    // Bits 11:10 -> sample rate (0b01 = 100 S/s)
    // Bit 8      -> repeat measurement
    // Bit 7      -> start MEAS1
    uint16_t fdc_conf = 0;
    fdc_conf |= (0b01 << 10);  // 100 S/s
    fdc_conf |= (1 << 8);      // repeat mode
    fdc_conf |= (1 << 7);      // enable MEAS1

    if (!write16(FDC_CONF, fdc_conf))
        return false;

    // eerste conversie laten lopen
    ThisThread::sleep_for(20ms);

    return true;
}

bool FDC1004::read_raw(uint32_t &raw)
{
    uint16_t msb, lsb;
    if (!read16(MEAS1_MSB, msb)) return false;
    if (!read16(MEAS1_LSB, lsb)) return false;

    // 24 bits: MSB[15:0], LSB[15:8]
    raw = (static_cast<uint32_t>(msb) << 8) | (lsb >> 8);
    return true;
}

bool FDC1004::read_pf(double &c_pf)
{
    uint32_t meas24;
    if (!read_raw(meas24)) {
        return false;
    }

    // sign-extend 24-bit twos-complement naar 32-bit
    int32_t signedMeas = static_cast<int32_t>(meas24);
    if (signedMeas & 0x00800000) { // bit 23
        signedMeas |= 0xFF000000;
    }

    const double SCALE = 524288.0; // 2^19 (FDC1004 datasheet)
    double offset_pf = _capdac * 3.125; // elke CAPDAC step = 3.125 pF

    c_pf = (static_cast<double>(signedMeas) / SCALE) + offset_pf;
    return true;
}
