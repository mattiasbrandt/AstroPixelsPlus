#pragma once
// Host I2C bus holding the registers of the PCA9685 boards written to it.
#include <cstdint>
#include <map>

class TwoWire
{
public:
    std::map<uint8_t, std::map<uint8_t, uint8_t>> regs;

    void beginTransmission(uint8_t address) { fAddress = address; fFirst = true; }
    void write(uint8_t value)
    {
        if (fFirst) fRegister = value;
        else regs[fAddress][fRegister++] = value;
        fFirst = false;
    }
    void endTransmission()
    {
        if (onWrite != nullptr && !fFirst) onWrite();
    }
    void requestFrom(uint8_t address, uint8_t) { fAddress = address; }
    int read() { return regs[fAddress][fRegister]; }

    void (*onWrite)() = nullptr;

private:
    uint8_t fAddress = 0;
    uint8_t fRegister = 0;
    bool fFirst = true;
};
extern TwoWire Wire;
