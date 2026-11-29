
#ifdef BUILD_FOR_ZEPHYR_WEST
#include "ZephyrI2cWrapper.h"
#include "PlatformDeterminationWire.h"

#ifndef IO_DISABLE_ZEPHYR_I2C

static ZephyrI2cWrapper defaultWireType;
WireType defaultWireTypePtr = &defaultWireType;

bool ZephyrI2cWrapper::wireRead(uint8_t addr, uint8_t *dst, size_t len) const {
    if (!isValid() || dst == nullptr || len == 0) {
        return false;
    }
    return i2c_read(i2cDev, dst, static_cast<uint32_t>(len), addr) == 0;
}

bool ZephyrI2cWrapper::wireWrite(uint8_t addr, const uint8_t *src, size_t len, int retries, bool sendStop) const {
    if (!isValid() || (src == nullptr && len > 0)) {
        return false;
    }

    struct i2c_msg msg{};
    msg.buf = const_cast<uint8_t*>(src);
    msg.len = static_cast<uint32_t>(len);
    msg.flags = I2C_MSG_WRITE | (sendStop ? I2C_MSG_STOP : 0);

    int maxRetries = retries < 0 ? 0 : retries;
    for (int attempt = 0; attempt <= maxRetries; ++attempt) {
        if (i2c_transfer(i2cDev, &msg, 1, addr) == 0) {
            return true;
        }
        if (attempt < maxRetries) {
            taskManager.yieldForMicros(50);
        }
    }
    return false;
}

void ioaWireBegin(const struct device* i2cDev) {
    defaultWireTypePtr->init(i2cDev);
}

bool ioaWireRead(WireType wire, int address, uint8_t* buffer, size_t len) {
    if (wire == nullptr || !wire->isValid()) {
        return false;
    }
    return wire->wireRead(static_cast<uint8_t>(address), buffer, len);
}

bool ioaWireWriteWithRetry(WireType wire, int address, const uint8_t* buffer, size_t len, int retriesAllowed, bool sendStop) {
    if (wire == nullptr || !wire->isValid()) {
        return false;
    }
    return wire->wireWrite(static_cast<uint8_t>(address), buffer, len, retriesAllowed, sendStop);
}

void ioaWireSetSpeed(WireType wire, long frequency) {
    if (wire == nullptr || !wire->isValid()) {
        return;
    }
    uint32_t speed;
    if (frequency <= 100000) {
        speed = I2C_SPEED_STANDARD;
    } else if (frequency <= 400000) {
        speed = I2C_SPEED_FAST;
    } else if (frequency <= 1000000) {
        speed = I2C_SPEED_FAST_PLUS;
    } else if (frequency <= 3400000) {
        speed = I2C_SPEED_HIGH;
    } else {
        speed = I2C_SPEED_ULTRA;
    }
    i2c_configure(wire->getDevice(), I2C_MODE_CONTROLLER | I2C_SPEED_SET(speed));
}

bool ioaWireReady(WireType wire, int address) {
    if (wire == nullptr || !wire->isValid()) {
        return false;
    }
    uint8_t dummy = 0;
    return wire->wireWrite(static_cast<uint8_t>(address), &dummy, 0, 0, true);
}

#endif

#ifndef IO_DISABLE_ZEPHYR_SPI

void SPIWithSettings::waitAndActiveCS() {
    if (!initializedYet) {
        init();
    }
    if (csPin != IO_PIN_NOT_DEFINED) {
        internalDigitalDevice().digitalWrite(csPin, LOW);
        waitABit();
    }
}

#endif

#endif
