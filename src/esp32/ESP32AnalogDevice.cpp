/*
 * Copyright (c) 2018 https://www.thecoderscorner.com (Dave Cherry).
 * This product is licensed under an Apache license, see the LICENSE file in the top-level directory.
 */

#include "AnalogDeviceAbstraction.h"

#ifdef ESP32

#include "ESP32AnalogDevice.h"
#include "IoLogging.h"

#if __has_include(<driver/dac.h>)
#include <driver/dac.h>
#define ESP_HAS_DAC
#else
#undef ESP_HAS_DAC
#endif

#include <AnalogDeviceAbstraction.h>

#if __has_include(<esp_idf_version.h>)
#include <esp_idf_version.h>
#endif

#if defined(ESP_IDF_VERSION) && ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 2, 0)
#define IOA_ADC_ATTEN_DEFAULT ADC_ATTEN_DB_12
#else
#define IOA_ADC_ATTEN_DEFAULT ADC_ATTEN_DB_11
#endif

#if IOA_USE_ESP_ADC_ONESHOT
static adc_oneshot_unit_handle_t adc1Handle = nullptr;
static adc_oneshot_unit_handle_t adc2Handle = nullptr;

static adc_oneshot_unit_handle_t getAdcUnitHandle(bool onAdc1) {
    adc_oneshot_unit_handle_t& handle = onAdc1 ? adc1Handle : adc2Handle;
    if(handle == nullptr) {
        adc_oneshot_unit_init_cfg_t initConfig = {};
        initConfig.unit_id = onAdc1 ? ADC_UNIT_1 : ADC_UNIT_2;
        if(adc_oneshot_new_unit(&initConfig, &handle) != ESP_OK) {
            serlogF2(SER_ERROR, "Failed to init ADC unit ", onAdc1 ? 1 : 2);
            handle = nullptr;
        }
    }
    return handle;
}
#endif

EspAnalogInputMode::EspAnalogInputMode(pinid_t pin) : onAdc1(false), adcChannelNum(0xff), pin(pin), attenuation(IOA_ADC_ATTEN_DEFAULT) {}

EspAnalogInputMode::EspAnalogInputMode(const EspAnalogInputMode& other) = default;

void EspAnalogInputMode::pinSetup() {
#if IOA_USE_ESP_ADC_ONESHOT
    if(adcChannelNum == 0xff) {
        adc_unit_t unit = ADC_UNIT_1;
        adc_channel_t channel = ADC_CHANNEL_0;
        if(adc_oneshot_io_to_channel(pin, &unit, &channel) == ESP_OK) {
            onAdc1 = (unit == ADC_UNIT_1);
            adcChannelNum = static_cast<uint8_t>(channel);
        }
    }
#else
    if(adcChannelNum == 0xff) {
        for (int ch = ADC1_CHANNEL_0; ch < ADC1_CHANNEL_MAX; ch++) {
            gpio_num_t gpio = GPIO_NUM_0;
            if (adc1_pad_get_io_num(static_cast<adc1_channel_t>(ch), &gpio) == ESP_OK && gpio == pin) {
                onAdc1 = true;
                adcChannelNum = ch;
                break;
            }
        }
    }

    if(adcChannelNum == 0xff) {
        for (int ch = ADC2_CHANNEL_0; ch < ADC2_CHANNEL_MAX; ch++) {
            gpio_num_t gpio = GPIO_NUM_0;
            if (adc2_pad_get_io_num(static_cast<adc2_channel_t>(ch), &gpio) == ESP_OK && gpio == pin) {
                onAdc1 = false;
                adcChannelNum = ch;
                break;
            }
        }
    }
#endif

    // there's a chance that this GPIO may have previously been registered as output, we should
    // ensure that it's initialised as input with no pull up/down.
    if(adcChannelNum != 0xff) {
        alterPinAttenuation(IOA_ADC_ATTEN_DEFAULT);
        gpio_config_t config;
        config.intr_type = GPIO_INTR_DISABLE;
        config.mode = GPIO_MODE_INPUT;
        config.pin_bit_mask = uint64_t(1) << uint64_t(pin);
        config.pull_down_en = GPIO_PULLDOWN_DISABLE;
        config.pull_up_en = GPIO_PULLUP_DISABLE;
        gpio_config(&config);
#if IOA_USE_ESP_ADC_ONESHOT
        auto handle = getAdcUnitHandle(onAdc1);
        if(handle != nullptr) {
            adc_oneshot_chan_cfg_t chanCfg = {};
            chanCfg.bitwidth = IOA_ESP_BIT_SELECTION;
            chanCfg.atten = static_cast<adc_atten_t>(attenuation);
            adc_oneshot_config_channel(handle, static_cast<adc_channel_t>(adcChannelNum), &chanCfg);
            configuredAttenuation = attenuation;
        }
#endif
    }
    else {
        serlogF2(SER_WARNING, "Did not find adc setting for ", pin);
    }
}

uint16_t EspAnalogInputMode::getCurrentReading() {
    // if the ADC is on the dac channel it must be turned off first.
#ifdef ESP_HAS_DAC
    if(pin == DAC1 || pin == DAC2) {
        dac_output_disable(pin == DAC1 ? DAC_CHANNEL_1 : DAC_CHANNEL_2);
    }
#endif
#if IOA_USE_ESP_ADC_ONESHOT
    auto handle = getAdcUnitHandle(onAdc1);
    if(handle == nullptr || adcChannelNum == 0xff) {
        return lastCached;
    }
    if(configuredAttenuation != attenuation) {
        adc_oneshot_chan_cfg_t chanCfg = {};
        chanCfg.bitwidth = IOA_ESP_BIT_SELECTION;
        chanCfg.atten = static_cast<adc_atten_t>(attenuation);
        adc_oneshot_config_channel(handle, static_cast<adc_channel_t>(adcChannelNum), &chanCfg);
        configuredAttenuation = attenuation;
    }
    int adcVal = 0;
    if(adc_oneshot_read(handle, static_cast<adc_channel_t>(adcChannelNum), &adcVal) == ESP_OK) {
        lastCached = static_cast<uint16_t>(adcVal);
        return lastCached;
    }
    return lastCached;
#else
    if(onAdc1) {
        adc1_config_channel_atten(static_cast<adc1_channel_t>(adcChannelNum), static_cast<adc_atten_t>(attenuation));
        return adc1_get_raw(static_cast<adc1_channel_t>(adcChannelNum));
    }
    else {
        int adcVal;
        adc2_config_channel_atten(static_cast<adc2_channel_t>(adcChannelNum), static_cast<adc_atten_t>(attenuation));
        if(adc2_get_raw(static_cast<adc2_channel_t>(adcChannelNum), IOA_ESP_BIT_SELECTION, &adcVal) == ESP_OK) {
            lastCached = adcVal;
            return adcVal;
        }
        return lastCached;
    }
#endif
}

EspAnalogOutputMode::EspAnalogOutputMode(pinid_t pin) : pin(pin), pwmChannel(0xff), pwmWidth(5000) {}

EspAnalogOutputMode::EspAnalogOutputMode(const EspAnalogOutputMode& other)  {
    pin = other.pin;
    pwmChannel = other.pwmChannel;
    pwmWidth = other.pwmWidth;
}

void EspAnalogOutputMode::pinSetup() {
    if(!isDac()) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
        ledcAttach(pin, pwmWidth, 8);
#else // older version of Arduino framework
        // for other than the dac ports, we need to set up PWM
        ledcSetup(pwmChannel, pwmWidth, 8);
        ledcAttachPin(pin, pwmChannel);
#endif
    }
    else {
#ifdef ESP_HAS_DAC
        dac_output_enable(pin == ESP32_DAC1 ? DAC_CHANNEL_1 : DAC_CHANNEL_2);
#endif
    }
}

void EspAnalogOutputMode::write(unsigned int newVal) const {
#ifdef ESP_HAS_DAC
    if(isDac()) {
        dac_output_voltage(pin == ESP32_DAC1 ? DAC_CHANNEL_1 : DAC_CHANNEL_2, newVal);
        return;
    }
#endif
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcWrite(pin, newVal);
#else
    ledcWrite(pwmChannel, newVal);
#endif
}

ESP32AnalogDevice::ESP32AnalogDevice() {
#if !IOA_USE_ESP_ADC_ONESHOT
    adc1_config_width(IOA_ESP_BIT_SELECTION);
#endif
}

void ESP32AnalogDevice::initPin(pinid_t pin, AnalogDirection direction) {
    if(direction != DIR_IN) {
        auto* gpio = gpioToPwmKey.getByKey(pin);
        if(!gpio) {
            EspAnalogOutputMode outputMode(pin);
            gpioToPwmKey.add(outputMode);
            gpio = gpioToPwmKey.getByKey(pin);
            gpio->setPwmChannel(gpioToPwmKey.count());
        }
        gpio->pinSetup();
    }
    else {
        auto* gpio = gpioToInputKey.getByKey(pin);
        if(!gpio) {
            EspAnalogInputMode inputMode(pin);
            gpioToInputKey.add(inputMode);
            gpio = gpioToInputKey.getByKey(pin);
        }
        gpio->pinSetup();
    }
}

void ESP32AnalogDevice::setCurrentFloat(pinid_t pin, float value) {
    if(value < 0.0F) value = 0.0F;
    auto compVal = (int)(value * 255.0F);
    if(compVal > 255) compVal = 255;
    setCurrentValue(pin, compVal);
    serlogF3(SER_IOA_DEBUG, "Flt set ", value, compVal);
}

ESP32AnalogDevice esp32AnalogDevice;
AnalogDevice* internalAnalogIo() {
    return &esp32AnalogDevice;
}

ESP32AnalogDevice& internalAnalogDevice() {
    return esp32AnalogDevice;
}


// borrowed for the ESP32TouchKeysAbstraction to avoid the use of another file.
volatile int espTouchIntCount = 0;

void esp32TouchKeyInterruptHandler(void* touchAbsAsVoid) {
    TaskManager::markInterrupted(0);
    espTouchIntCount = espTouchIntCount + 1;
}

#endif
