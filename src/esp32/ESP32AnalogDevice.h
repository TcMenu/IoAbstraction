/*
 * Copyright (c) 2018 https://www.thecoderscorner.com (Dave Cherry).
 * This product is licensed under an Apache license, see the LICENSE file in the top-level directory.
 */

#if !defined(IOA_ESP32ANALOGDEVICE_H) && defined(ESP32)
#define IOA_ESP32ANALOGDEVICE_H

#include <BTreeList.h>
#include <AnalogDeviceAbstraction.h>
#if __has_include(<esp_adc/adc_oneshot.h>)
#define IOA_USE_ESP_ADC_ONESHOT 1
#include <esp_adc/adc_oneshot.h>
#else
#define IOA_USE_ESP_ADC_ONESHOT 0
#include <driver/adc.h>
#endif

// although in some environments a bit width default is available it's not everywhere
#if (defined(SOC_ADC_MAX_BITWIDTH) && SOC_ADC_MAX_BITWIDTH == 13) || (defined(SOC_ADC_RTC_MAX_BITWIDTH) && SOC_ADC_RTC_MAX_BITWIDTH == 13)
#define IOA_ADC_BITS 13
#define IOA_ADC_MAX 8192
#if IOA_USE_ESP_ADC_ONESHOT
#define IOA_ESP_BIT_SELECTION ADC_BITWIDTH_13
#else
#define IOA_ESP_BIT_SELECTION ADC_WIDTH_BIT_13
#endif
#else
#define IOA_ADC_BITS 12
#define IOA_ADC_MAX 4096
#if IOA_USE_ESP_ADC_ONESHOT
#define IOA_ESP_BIT_SELECTION ADC_BITWIDTH_12
#else
#define IOA_ESP_BIT_SELECTION ADC_WIDTH_BIT_12
#endif
#endif


#define ESP32_DAC1 25
#define ESP32_DAC2 26

class EspAnalogOutputMode {
private:
    pinid_t pin;
    uint16_t pwmChannel;
    uint16_t pwmWidth;
public:
    explicit EspAnalogOutputMode(pinid_t pin);
    EspAnalogOutputMode(const EspAnalogOutputMode& other) = default;
    EspAnalogOutputMode& operator=(const EspAnalogOutputMode& other) = default;

    [[nodiscard]] bool isDac() const { return pin == ESP32_DAC1 || pin == ESP32_DAC2; }
    [[nodiscard]] pinid_t getKey() const { return pin; }
    [[nodiscard]] uint16_t getPwmChannel() const { return pwmChannel; }
    void setPwmChannel(uint16_t ch) { pwmChannel = ch; }
    void pinSetup();
    void write(unsigned int newVal) const;
};

class EspAnalogInputMode {
private:
    bool onAdc1;
    uint8_t adcChannelNum;
    pinid_t pin;
    uint8_t attenuation;
    uint8_t configuredAttenuation = 0xff;
    uint16_t lastCached = 0;
public:
    [[nodiscard]] pinid_t getKey() const { return pin; }
    explicit EspAnalogInputMode(pinid_t pin);
    EspAnalogInputMode(const EspAnalogInputMode& other) = default;
    EspAnalogInputMode& operator=(const EspAnalogInputMode& other) = default;

    void pinSetup();
    void alterPinAttenuation(uint8_t atten) { attenuation = atten; }

    [[nodiscard]] bool isOnDAC1() const { return onAdc1;}
    [[nodiscard]] uint8_t getChannel() const { return adcChannelNum;}

    uint16_t getCurrentReading();
};

class ESP32AnalogDevice : public AnalogDevice {
private:
    BtreeList<pinid_t,EspAnalogOutputMode> gpioToPwmKey;
    BtreeList<pinid_t,EspAnalogInputMode> gpioToInputKey;
public:
    /**
	 * Initialise the ESP32 device with a given read and write bit resolution, on AVR and
	 * On ESP32 it is 12 bit input, 8 output.
	 */
	ESP32AnalogDevice();

	int getMaximumRange(AnalogDirection dir, pinid_t /*pin*/) override { return (dir == DIR_OUT) ? 255 : IOA_ADC_MAX; }

    int getBitDepth(AnalogDirection direction, pinid_t /*pin*/) override { return (direction == DIR_OUT) ? 8 : IOA_ADC_BITS; }

	unsigned int getCurrentValue(pinid_t pin) override {
	    auto input = gpioToInputKey.getByKey(pin);
	    return input != nullptr ? input->getCurrentReading() : 0;
	}

	float getCurrentFloat(pinid_t pin) override {
        auto maxValue = (float)getMaximumRange(DIR_IN, pin);
        return float(getCurrentValue(pin)) / maxValue;
	}

	void setCurrentFloat(pinid_t pin, float value) override;

    void initPin(pinid_t pin, AnalogDirection direction) override;

	void setCurrentValue(pinid_t pin, unsigned int newVal) override {
	    auto output = gpioToPwmKey.getByKey(pin);
	    if(output != nullptr) output->write(newVal);
    }

    /**
     * Allows you to get access to the extended led controller parameters if it is a PWM configured pin.
     * @param pin the pin to get the configuration for
     * @return either null if not set up, or an output object
     */
    [[nodiscard]] EspAnalogOutputMode* getEspOutputMode(pinid_t pin) const {
	    return gpioToPwmKey.getByKey(pin);
	}

    /**
     * Allows you to get access to the extended input setup parameters if it is an input configured pin.
     * @param pin the pin to get the configuration for
     * @return either null if not set up, or an input object
     */
	[[nodiscard]] EspAnalogInputMode* getEspInputMode(pinid_t pin) const {
	    return gpioToInputKey.getByKey(pin);
	}
};

// for older code, mimic the name as ArduinoAnalogDevice so that code still compiles
typedef ESP32AnalogDevice ArduinoAnalogDevice;

ESP32AnalogDevice& internalAnalogDevice();

#endif //IOA_ESP32ANALOGDEVICE_H
