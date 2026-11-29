/*
 * Copyright (c) 2018 https://www.thecoderscorner.com (Dave Cherry)..
 * This product is licensed under an Apache license, see the LICENSE file in the top-level directory.
 */

#ifndef ZEPHYR_DIGITAL_IO_H
#define ZEPHYR_DIGITAL_IO_H

#include <zephyr/drivers/gpio.h>

#define INPUT 0x01
#define INPUT_PULLUP 0x02
#define OUTPUT 0xff
#define RISING 0x01
#define FALLING 0x02
#define CHANGE 0x03
#define PROGMEM
#define HIGH 1
#define LOW 0

#define bitRead(value, bit) (((value) & (1 << (bit))) != 0)
#define bitSet(value, bit) ((value) |= (1UL << (bit)))
#define bitClear(value, bit) ((value) &= ~(1UL << (bit)))
#define bitWrite(value, bit, bitvalue) (bitvalue ? bitSet(value, bit) : bitClear(value, bit))

#include <PlatformDetermination.h>

#ifndef ZEPHYR_IOA_GPIO_ARR_SIZE
#define ZEPHYR_IOA_GPIO_ARR_SIZE 16
#endif

class ZephyrGpioMapping {
private:
    pinid_t ioaPin = 0;
    gpio_dt_spec gpioSpec{};
public:
    ZephyrGpioMapping() = default;
    ZephyrGpioMapping(const ZephyrGpioMapping&) = default;
    ZephyrGpioMapping(ZephyrGpioMapping&&) = default;
    ZephyrGpioMapping& operator=(const ZephyrGpioMapping&) = default;
    ZephyrGpioMapping(const gpio_dt_spec& gpioSpec, int ioaPin) : ioaPin(ioaPin), gpioSpec(gpioSpec) {}

    [[nodiscard]] pinid_t getIoAPin() const { return ioaPin; }
    [[nodiscard]] const gpio_dt_spec* getGpioSpec() const { return gpioSpec.port != nullptr ? &gpioSpec : nullptr; }
};

/**
 * Zephyr uses a device tree to identify GPIOs. However, IoAbstraction uses pin numbers to identify the GPIO pins,
 * so it needs a way to map the provided GPIO entry to pins. The provided mapping will use the IOA pin
 * as the key to identify the GPIO pin.
 *
 * IoAbstraction's GPIO is used heavily inside the library for reading pins values and writing new ones. In order to
 * make this class interrupt safe on all processors we have avoided using a list to store the pins and instead use an
 * array of pin number to GPIO definition. This gives you 16 GPIO that you can use with digital or analog and makes it
 * very fast indeed. You can increase this number by setting the ZEPHYR_IOA_GPIO_ARR_SIZE (default 16) to a larger number.
 *
 * It is assumed that the GPIO has already been configured for the desired mode and speed before calling this method.
 * @param desc the pin mapping for IoAbstraction device to use must be smaller than ZEPHYR_IOA_GPIO_ARR_SIZE
 */
void appendIoaPin(const ZephyrGpioMapping& desc);

/**
 * Get hold of the GPIO mapping structure for the given pin.
 * @param pin the pin number to get the mapping for.
 * @return the mapping for the given pin.
 */
const ZephyrGpioMapping& getMappingAtPosition(uint16_t pin);

#endif
