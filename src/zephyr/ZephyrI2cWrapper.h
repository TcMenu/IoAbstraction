
#ifndef IO_ABSTRACTION_ZEPHYRI2CWRAPPER_H
#define IO_ABSTRACTION_ZEPHYRI2CWRAPPER_H

#include <TaskPlatformDeps.h>
#include <IoAbstraction.h>
#define TC_TIMEOUT_UINT_MS 1000

#ifndef IO_DISABLE_ZEPHYR_I2C
#include <zephyr/drivers/i2c.h>

class ZephyrI2cWrapper {
private:
    const struct device* i2cDev = nullptr;
public:
    [[nodiscard]] bool isValid() const { return i2cDev != nullptr && device_is_ready(i2cDev); }
    [[nodiscard]] const struct device* getDevice() const { return i2cDev; }
    void init(const struct device* i2c) {
        i2cDev = i2c;
    }
    bool wireRead(uint8_t addr, uint8_t *dst, size_t len) const;
    bool wireWrite(uint8_t addr, const uint8_t *src, size_t len, int retries, bool sendStop) const;
};

typedef ZephyrI2cWrapper* WireType;
void ioaWireBegin(const struct device* i2cDev);
#else

typedef void* WireType;
void ioaWireBegin(WireType* handleI2c);

#endif

#ifndef IO_DISABLE_ZEPHYR_SPI
#include <zephyr/drivers/spi.h>

#define TC_SPI_WRITE_AVAILABLE

class SPIWithSettings {
private:
    const struct device* spiBus;
    uint32_t speed;
    pinid_t csPin;
    bool initializedYet = false;
    struct spi_config spiConfig{};
public:
    SPIWithSettings(const struct device* bus, const pinid_t cs) : spiBus(bus), speed(10000000), csPin(cs) {}
    SPIWithSettings(const struct device* bus, const pinid_t cs, uint32_t speed) : spiBus(bus), speed(speed), csPin(cs) {}
    SPIWithSettings(const SPIWithSettings&) = default;
    SPIWithSettings& operator=(const SPIWithSettings&) = default;

    void init() {
        spiConfig.frequency = speed;
        spiConfig.operation = SPI_OP_MODE_CONTROLLER | SPI_WORD_SET(8) | SPI_TRANSFER_MSB;
        if (csPin != IO_PIN_NOT_DEFINED) {
            internalDigitalDevice().pinMode(csPin, OUTPUT);
            internalDigitalDevice().digitalWrite(csPin, HIGH);
        }
        initializedYet = true;
    }

    void waitABit() {
        if (!initializedYet) {
            init();
        }
        k_busy_wait(1);
    }

    void waitAndActiveCS();

    void waitAndDeactivateCS() {
        if (csPin != IO_PIN_NOT_DEFINED) {
            waitABit();
            internalDigitalDevice().digitalWrite(csPin, HIGH);
            waitABit();
        }
    }

    bool write(const uint8_t* data, const size_t size) {
        if (spiBus == nullptr || !device_is_ready(spiBus) || data == nullptr || size == 0) {
            return false;
        }
        waitAndActiveCS();
        struct spi_buf txBuf = { .buf = const_cast<uint8_t*>(data), .len = size };
        struct spi_buf_set txSet = { .buffers = &txBuf, .count = 1 };
        int res = spi_write(spiBus, &spiConfig, &txSet);
        waitAndDeactivateCS();
        return res == 0;
    }

    bool transferSPI(uint8_t* rdwr, const size_t len) {
        if (spiBus == nullptr || !device_is_ready(spiBus) || rdwr == nullptr || len == 0) {
            return false;
        }
        waitAndActiveCS();
        struct spi_buf txBuf = { .buf = rdwr, .len = len };
        struct spi_buf_set txSet = { .buffers = &txBuf, .count = 1 };
        struct spi_buf rxBuf = { .buf = rdwr, .len = len };
        struct spi_buf_set rxSet = { .buffers = &rxBuf, .count = 1 };
        int res = spi_transceive(spiBus, &spiConfig, &txSet, &rxSet);
        waitAndDeactivateCS();
        return res == 0;
    }
};

#endif

#endif
