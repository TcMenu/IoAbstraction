/*
 * Copyright (c) 2018 https://www.thecoderscorner.com (Dave Cherry)..
 * This product is licensed under an Apache license, see the LICENSE file in the top-level directory.
 */

#if defined(BUILD_FOR_ZEPHYR_WEST)

#include "ZephyrDigitalIO.h"

#include <zephyr/drivers/gpio.h>
#include <IoLogging.h>

#include "BasicIoAbstraction.h"

struct ZephyrGpioInterrupt {
    struct gpio_callback gpioCallback{};
    RawIntHandler interruptHandler = nullptr;
};

static ZephyrGpioMapping zephyrDigitalIO[ZEPHYR_IOA_GPIO_ARR_SIZE];
static const ZephyrGpioMapping emptyMapping;
static ZephyrGpioInterrupt zephyrInterrupts[ZEPHYR_IOA_GPIO_ARR_SIZE];

static void zephyrGpioCallbackHandler(const struct device *port, struct gpio_callback *cb, gpio_port_pins_t pins) {
    ARG_UNUSED(port);
    ARG_UNUSED(pins);
    auto *intData = CONTAINER_OF(cb, ZephyrGpioInterrupt, gpioCallback);
    if (intData->interruptHandler != nullptr) {
        intData->interruptHandler();
    }
}

const ZephyrGpioMapping& getMappingAtPosition(uint16_t pin) {
    if (pin >= ZEPHYR_IOA_GPIO_ARR_SIZE) return emptyMapping;
    return zephyrDigitalIO[pin];
}

void appendIoaPin(const ZephyrGpioMapping& desc) {
    if (desc.getIoAPin() >= ZEPHYR_IOA_GPIO_ARR_SIZE || !gpio_is_ready_dt(desc.getGpioSpec())) {
        serlogF2(SER_ERROR, "!IOA pin: ", desc.getIoAPin());
        return;
    }
    zephyrDigitalIO[desc.getIoAPin()] = desc;
}

void BasicIoAbstraction::pinDirection(pinid_t pin, uint8_t mode) {
    if (pin >= ZEPHYR_IOA_GPIO_ARR_SIZE || zephyrDigitalIO[pin].getGpioSpec() == nullptr) return;
    if (mode == INPUT) {
        gpio_pin_configure_dt(zephyrDigitalIO[pin].getGpioSpec(), GPIO_INPUT);
    } else if (mode == INPUT_PULLUP) {
        gpio_pin_configure_dt(zephyrDigitalIO[pin].getGpioSpec(), GPIO_INPUT | GPIO_PULL_UP);
    } else if (mode == OUTPUT) {
        gpio_pin_configure_dt(zephyrDigitalIO[pin].getGpioSpec(), GPIO_OUTPUT);
    }
}

void BasicIoAbstraction::writeValue(pinid_t pin, uint8_t value) {
    if (pin >= ZEPHYR_IOA_GPIO_ARR_SIZE || zephyrDigitalIO[pin].getGpioSpec() == nullptr) return;
    gpio_pin_set_dt(zephyrDigitalIO[pin].getGpioSpec(), value ? 1 : 0);
}

uint8_t BasicIoAbstraction::readValue(pinid_t pin) {
    if (pin >= ZEPHYR_IOA_GPIO_ARR_SIZE || zephyrDigitalIO[pin].getGpioSpec() == nullptr) return 0;
    int val = gpio_pin_get_dt(zephyrDigitalIO[pin].getGpioSpec());
    return val > 0 ? HIGH : LOW;
}

void BasicIoAbstraction::attachInterrupt(pinid_t pin, RawIntHandler interruptHandler, uint8_t mode) {
    if (pin >= ZEPHYR_IOA_GPIO_ARR_SIZE || zephyrDigitalIO[pin].getGpioSpec() == nullptr) return;
    const gpio_dt_spec* spec = zephyrDigitalIO[pin].getGpioSpec();
    if (zephyrInterrupts[pin].interruptHandler != nullptr) {
        gpio_remove_callback_dt(spec, &zephyrInterrupts[pin].gpioCallback);
    }
    zephyrInterrupts[pin].interruptHandler = interruptHandler;
    if (interruptHandler != nullptr) {
        uint32_t flags = (mode == CHANGE) ? GPIO_INT_EDGE_BOTH : (mode == RISING) ? GPIO_INT_EDGE_RISING : GPIO_INT_EDGE_FALLING;
        gpio_init_callback(&zephyrInterrupts[pin].gpioCallback, zephyrGpioCallbackHandler, BIT(spec->pin));
        gpio_add_callback_dt(spec, &zephyrInterrupts[pin].gpioCallback);
        gpio_pin_interrupt_configure_dt(spec, flags);
    } else {
        gpio_pin_interrupt_configure_dt(spec, GPIO_INT_DISABLE);
    }
}

void BasicIoAbstraction::writePort(pinid_t port, uint8_t portVal) {
    // unsupported
}

uint8_t BasicIoAbstraction::readPort(pinid_t port) {
    // unsupported
    return 0xff;
}

BasicIoAbstraction internalIoAbstraction;

IoAbstractionRef internalDigitalIo() {
    return &internalIoAbstraction;
}

#endif
