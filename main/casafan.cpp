/*
  casafan
  Project: mqttFan (CasaFan 433.92 MHz bridge)
  License: GNU GENERAL PUBLIC LICENSE Version 3, 29 June 2007
  Author: Akira Shimahara

  CasaFan DC Big Smooth command layer on top of the CC1101 component: see casafan.h.
  Frame format and timings come from logs (reverse engineered from a
  real remote).
*/

#include "casafan.h"

#include <format>

#include "esp_log.h"

#include "sdkconfig.h"

static const char *TAG = "Casafan";

Casafan::Casafan(Cc1101* radio, DeviceDatas* pDatas)
    : _radio(radio), _pDatas(pDatas)
{
    _txMutex = xSemaphoreCreateMutex();
    if (_txMutex == nullptr)
        ESP_LOGE(TAG, "failed to create the TX mutex");

    if (_radio == nullptr)
        ESP_LOGE(TAG, "Error Casafan constructor: no radio attached");

    if (_pDatas == nullptr)
        ESP_LOGE(TAG, "Error Casafan constructor: no device data attached");

}

Casafan::~Casafan()
{
    const esp_err_t err = stop();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "stop failed: %s", esp_err_to_name(err));
    }
    if (_txMutex != nullptr) {
        vSemaphoreDelete(_txMutex);
        _txMutex = nullptr;
    }
}

// -------------------------------------------------------------------------
// Lifecycle
// -------------------------------------------------------------------------

esp_err_t Casafan::start()
{
    if (_radio == nullptr) {
        ESP_LOGE(TAG, "no radio attached");
        return ESP_ERR_INVALID_STATE;
    }
    if (_started) 
        return ESP_OK;

    // The radio calls onRaw() from its RX task for every captured frame
    _radio->registerRawCallback(&Casafan::onRaw, this);

    esp_err_t err = _radio->startRawRx();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "start raw RX failed: %s", esp_err_to_name(err));
        return err;
    }

    err = _radio->startRawTx();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "start raw TX failed: %s", esp_err_to_name(err));
        (void) _radio->stopRawRx();
        return err;
    }

    err = _radio->beginRx();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "enter RX failed: %s", esp_err_to_name(err));
        (void) _radio->stopRawRx();
        return err;
    }

    _started = true;
   
    return ESP_OK;
}

esp_err_t Casafan::stop()
{
    if ((!_started) || (_radio == nullptr)) {
        _started = false;
        return ESP_OK;
    }

    const esp_err_t err = _radio->stopRawRx();
    _started = false;
    return err;
}

void Casafan::setDefaultState()
{
    _pDatas->setByKey(DataKey::power, "OFF");
    _pDatas->setByKey(DataKey::speed, 1);
    _pDatas->setByKey(DataKey::direction, "forward");
}

// -------------------------------------------------------------------------
// Transmit
// -------------------------------------------------------------------------
void Casafan::setSpeed(uint8_t speed)
{
    ESP_LOGD(TAG, "Changing speed to %u", static_cast<unsigned>(speed));
    if (speed > 6) {
        ESP_LOGE(TAG, "invalid speed %u (0 = off, 1..6)", static_cast<unsigned>(speed));
        return;
    }

    CasaFanState state;
    state.speed = speed;
    state.direction = (_pDatas->getByKey(DataKey::direction) == "reverse") ? 
                                    direction_t::UPWARD : direction_t::DOWNWARD;
    
    if(sendCmd(state) != ESP_OK)
        return;

    if (speed == 0){
        _pDatas->setByKey(DataKey::power, "OFF");
        _pDatas->setByKey(DataKey::speed, 1); // when switching of automatically set speed to 1
    } else {
        _pDatas->setByKey(DataKey::power, "ON");
        _pDatas->setByKey(DataKey::speed, speed);
    }

    if (_frameCallback) 
        _frameCallback(); // Notify the registered callback about change (only for led)
    
}

void Casafan::setLight(bool on)
{
    ESP_LOGD(TAG, "Toggling light to %s - Not implemented here", on ? "ON" : "OFF");
}

void Casafan::setDirection(bool forward)
{
    ESP_LOGD(TAG, "Toggling direction to %s", 
                        (!forward) ? "UPWARD": "DOWNWARD" );
    
    CasaFanState state;
    state.speed = static_cast<uint8_t>(std::stoi(_pDatas->getByKey(DataKey::speed)));
    state.direction = (!forward) ? direction_t::UPWARD : direction_t::DOWNWARD;
    
    if(sendCmd(state) != ESP_OK)
        return;

    _pDatas->setByKey(DataKey::direction, 
                (!forward) ? "reverse" : "forward" );

    if (_frameCallback) 
        _frameCallback(); // Notify the registered callback about the direction change (only for led)
    
}

esp_err_t Casafan::sendCmd(const CasaFanState& state, int repeat)
{
    if (_radio == nullptr) {
        ESP_LOGE(TAG, "no radio attached");
        return ESP_ERR_INVALID_STATE;
    }
   
    if ((repeat < 1) || (repeat > CONFIG_CASFAN_FRAME_REPEAT)) {
        ESP_LOGE(TAG, "invalid repeat %d (expected 1..%d)", repeat, CONFIG_CASFAN_FRAME_REPEAT);
        return ESP_ERR_INVALID_ARG;
    }
    if (_txMutex == nullptr) {
        ESP_LOGE(TAG, "TX mutex not available");
        return ESP_ERR_INVALID_STATE;
    }

    std::vector<int32_t> singleFrame = buildSingleFrame(state);

    // Build the full burst by repeating the single frame
    std::vector<int32_t> fullBurst;
    fullBurst.reserve(singleFrame.size() * repeat); // Prevents reallocations

    for (std::size_t r = 0; r < repeat; ++r) {
        fullBurst.insert(fullBurst.end(), singleFrame.begin(), singleFrame.end());
    }

    if (xSemaphoreTake(_txMutex, portMAX_DELAY) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }

    const esp_err_t err = _radio->sendRawOok(fullBurst);

    xSemaphoreGive(_txMutex);

    if (err != ESP_OK) 
        ESP_LOGE(TAG, "transmit failed: %s", esp_err_to_name(err));
    else
        ESP_LOGI(TAG, "Transmitting Raw: Generated %d frames (%d total timing values)", 
                                                            repeat, (int)fullBurst.size());
    return err;
}

// Static
std::vector<int32_t> Casafan::buildSingleFrame(const CasaFanState& state)
{
    std::bitset<31> cmdBits = Casafan_skeleton;

    uint32_t raw = static_cast<uint32_t>(cmdBits.to_ulong());

    // Clear bits 16-30 (0x7FFF << 16) AND bits 4-6 (0x07 << 4)
    // Using ~(...) keeps all other bits intact
    raw &= ~((0x7FFFU << 16) | (0x07U << 4));

    //Add address to the frame (15 bits) at bits 16..30.
    raw |= (static_cast<uint32_t>(CONFIG_CASFAN_ADDRESS & 0x7FFF) << 16);

    //Add speed to the frame (3 bits) at bits 4..6.
    raw |= (static_cast<uint32_t>(state.speed & 0x7) << 4);

    // Write the updated value back into the bitset
    cmdBits = std::bitset<31>(raw);

    bool downward = state.direction == direction_t::DOWNWARD;
    if (downward) {
        cmdBits.reset(14); // Clear bit 14 for DOWNWARD
    } else {
        cmdBits.set(14); // Set bit 14 for UPWARD
    }

    ESP_LOGD(TAG, "building Single Frame: %s", 
                                    cmdBits.to_string().c_str());

    // Build the timings for the frame based on the bitset
    std::vector<int32_t> pulses;
    pulses.push_back(CASAFAN_TE_SHORT); // leading orphan mark

    for (std::size_t i = 0; i < cmdBits.size(); ++i) {
        if (cmdBits[30-i]) { 
            pulses.push_back(-CASAFAN_TE_LONG);
            pulses.push_back(CASAFAN_TE_SHORT);
        } else {
            pulses.push_back(-CASAFAN_TE_SHORT);
            pulses.push_back(CASAFAN_TE_LONG);
        }
    }
    pulses.push_back(CASAFAN_GAP); // trailing gap

    return pulses;
}


// -------------------------------------------------------------------------
// Receive
// -------------------------------------------------------------------------
// Receive a raw frame from the radio, decode it and store it in device data 
// Data are automatically sent via MQTT.
void Casafan::onRaw(const std::vector<int32_t>& timings)
{
    // Fixed skeleton bits must match, then the 15 bit address is extracted

    // A clean frame is 1 leading mark + 31 x (space, mark) = 63 timings. The radio
    // appends one +/-_rxIdleUs terminator after the last pulse (index 63) which is not
    // part of the frame: everything from index 63 on is ignored.
    if (timings.size() < 63) {
        ESP_LOGW(TAG, "Raw frame too short: %zu pulses", timings.size());
        return;
    }

    // The capture must have ended on the idle gap: the last pulse of a clean frame is a
    // mark, so its terminator is a long space (negative). Anything else means the frame
    // was cut mid-way and must not be decoded.
    if ((timings.size() > 63) && (timings[63] > -600)) {
        ESP_LOGW(TAG, "Raw frame does not end on a gap: last= %d", timings[63]);
        return;
    }

    std::bitset<31> bits {}; // bit i = frame bit i, bits.size() == 31 (compile time)
    

    for (size_t i = 0; i < bits.size(); i++) {
        const int32_t space = timings[1 + 2 * i];
        const int32_t mark  = timings[1 + 2 * i + 1];

        bool space_long = std::abs(space) >= 600; // 600 us = 1.2 TE (short = 0.5 TE, long = 1.5 TE)
        bool mark_long  = std::abs(mark)  >= 600;

        if (!space_long && mark_long) 
            bits[30-i] = 0;
        else if (space_long && !mark_long) 
            bits[30-i] = 1;
        else { // ambiguous pulse pair - not a clean CasaFan frame
            ESP_LOGW(TAG, "Raw frame pair %zu ambiguous: space= %d mark= %d", i, space, mark);
            return;
        }
    }

    if ((~Casafan_free & bits) != Casafan_skeleton) {
        ESP_LOGW(TAG, "Received frame does not match CasaFan expectation %s", 
                                                            bits.to_string().c_str());
        return;
    } else {
        // Address is bits 16..30 (15 bits) of the frame
        uint16_t address = static_cast<int16_t>(bits.to_ulong() >> 16);

        if (address == CONFIG_CASFAN_ADDRESS) {
            ESP_LOGD(TAG, "Received CasaFan frame with matching address %s - %s", 
                                    (std::format("0x{:04X}", address)).c_str(), 
                                    bits.to_string().c_str());
           
        } else {
            ESP_LOGW(TAG, "Received CasaFan frame with non-matching address %s. Data are ignored.", 
                                    (std::format("0x{:04X}", address)).c_str());
            return;
        }
    }

    Casafan::CasaFanState state = _decodeCommand(bits);
    ESP_LOGD(TAG, "Direction %s - speed %d", 
            state.direction == direction_t::UPWARD ? "UPWARD" : "DOWNWARD", 
            state.speed);

    // Update the device data structure with the new fan state
    _pDatas->setByKey(DataKey::power, state.speed > 0 ? "ON" : "OFF");

    if (state.speed > 0)
        _pDatas->setByKey(DataKey::speed, state.speed);


    _pDatas->setByKey(DataKey::direction, 
        state.direction == direction_t::UPWARD ? "reverse" : "forward" );

    if (_frameCallback) 
        _frameCallback();

}

// Static helper to decode the function bits of a 32 bit CasaFan frame into a CasaFanCommand
Casafan::CasaFanState Casafan::_decodeCommand(const std::bitset<31>& bits)
{
    Casafan::CasaFanState state;
    
    if (bits[14] == 1)  // bit 14 = direction bit
        state.direction = direction_t::UPWARD;
    else
        state.direction = direction_t::DOWNWARD;
    
    if (bits[8] == 1)  // bit 8 = light bit
        state.lightOn = true;
    else
        state.lightOn = false;

    state.speed = static_cast<uint8_t>((bits.to_ulong() >> 4) & 0x07);

    return state;   
}

