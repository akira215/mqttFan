/*
  casafan
  Project: mqttFan (CasaFan 433.92 MHz bridge)
  License: GNU GENERAL PUBLIC LICENSE Version 3, 29 June 2007
  Author: Akira Shimahara

  CasaFan DC Big Smooth command layer on top of the CC1101 component.

  The class owns no radio: the Cc1101 object is created and initialised by the
  caller (main) and only injected here. Casafan builds the 31-bit frames with
  casafan_protocol.h, sends them through Cc1101::sendRawOok() and decodes the
  frames the radio receives (Cc1101::registerRawCallback -> onRaw()).

  The class is managing the device state via deviceDatas class, which is injected 
  by the caller (main). The state is updated when a command is sent or when a 
  valid frame is received. Warning, calling getValue on a data automatically consume
  the data and it is not reported anymore.

  The address of the fan is set up using Kconfig (CONFIG_CASFAN_ADDRESS).
*/

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include <bitset>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "cc1101.h"
#include "deviceDatas.h"
//#include "casafan_protocol.h"

class Casafan final
{
private:
    enum class direction_t : uint8_t {
            DOWNWARD,
            UPWARD
    };
    struct CasaFanState {
        
        uint8_t speed = 0;  // 0=Off, 1..6 = speed 1-6
        direction_t direction = direction_t::DOWNWARD;
        bool lightOn = false;
    };

public:
    /// @brief callback type invoked for every valid CasaFan frame received
    using frameCallback_t = std::function<void(void)>;

    /// @brief Bind the CasaFan layer to a ready radio (init() + loadRadioProfile() done)
    /// @param radio the CC1101 component instance, kept by the caller (not owned)
    /// @param pDatas pointer to the device data instance, kept by the caller (not owned)
    explicit Casafan(Cc1101* radio, DeviceDatas* pDatas);
    ~Casafan();

    Casafan(const Casafan&) = delete;            // owns the TX mutex and the RX callback
    Casafan& operator=(const Casafan&) = delete;

    // ---------------------------------------------------------------------
    // Lifecycle
    // ---------------------------------------------------------------------

    /// @brief Register onRaw() on the radio, start raw RX/TX and enter RX
    /// @return ESP_OK, ESP_ERR_INVALID_STATE (no radio) or a Cc1101 error
    /// @note Call once, after Cc1101::init() and Cc1101::loadRadioProfile()
    esp_err_t start();

    /// @brief Stop the raw RX capture (the radio itself stays alive, still owned by main)
    esp_err_t stop();

    /// @brief True once start() succeeded and stop() was not called
    bool isStarted() const { return _started; }

    /// @brief Set the default state of the fan at start up
    /// @note No clue on the physical state of the fan at boot, 
    /// so we assume it is off and forward direction.
    void setDefaultState();
    
    // ---------------------------------------------------------------------
    // Transmit
    // ---------------------------------------------------------------------

    /// @brief Set the speed: 0 = off, 1..6
    void setSpeed(uint8_t speed);

    /// @brief Toggle the light
    void setLight(bool on);

    /// @brief Reverse the rotation: off, wait CONFIG_CASFAN_DIRECTION_DELAY_MS, then
    ///        CASAFAN_DIRECTION (a spinning blade must never be reversed)
    /// @note Blocks for the delay, holding the TX lock so no command slips in between
    /// "forward" = DOWNWARDand "reverse" = UPWARD.
    void setDirection(bool forward);

    // ---------------------------------------------------------------------
    // Receive
    // ---------------------------------------------------------------------

    /// @brief Raw frame handler registered on the radio (Cc1101::registerRawCallback)
    /// @note Decodes the timings with casafan_try_decode(), logs the recognised frame and
    ///       forwards it to the registered frame handler. Called from the radio RX task.
    void onRaw(const std::vector<int32_t>& timings);

    /// @brief Register the handler called for every valid CasaFan frame received.
    /// @param func pointer to the method ex: &Main::onFanFrame
    /// @param instance instance of the object for this handler (ex: this)
    template<typename C>
    void registerFrameHandler(void (C::* func)(void), C* instance) {
        _frameCallback = [func, instance]() {
            (instance->*func)();
        };
    }

private:
    // Mark by each 1 the bit that can vary in a valid CasaFan frame, 0 = fixed bit that must match the skeleton     
    static constexpr std::bitset<31> Casafan_free{0b1111111'11111111'01000001'01110000}; 

    // Skeleton = a captured "off" frame without adress or data, only the fixed protocol bits are preserved.
    // Both masks are 31 bits wide (the frame itself): bit i = frame bit i, decoded into a
    // std::bitset<31>, so there is no bit 31 to read or compare by construction.
    static constexpr std::bitset<31> Casafan_skeleton{0b0000000'00000000'10000000'00001001}; 

    static constexpr int32_t CASAFAN_TE_SHORT = 420;
    static constexpr int32_t CASAFAN_TE_LONG  = 780;
    static constexpr int32_t CASAFAN_GAP      = -9600; // inter-frame gap (~9.6ms)

    /// @brief Send one button press (repeat identical frames, default 6)
    /// @param repeat frames to send, 1..CONFIG_CASFAN_FRAME_REPEAT (6 = 384 timings, the RMT TX limit)
    /// @return ESP_OK, ESP_ERR_INVALID_ARG, ESP_ERR_INVALID_STATE (read only, no address
    ///         set, or no radio) or a Cc1101 error
    /// @note This send the current state of the fan (speed, direction, light) as recorded
    /// in device data, it should be updated first.
    esp_err_t sendCmd(const CasaFanState& state, int repeat = CONFIG_CASFAN_FRAME_REPEAT);

    // build a single frame pulse sequence from the state
    static std::vector<int32_t> buildSingleFrame(const CasaFanState& state);

    // Decode state from a 31-bit frame, return the decoded state or a default state if the frame is invalid
    static CasaFanState _decodeCommand(const std::bitset<31>& bits);

    Cc1101*             _radio {nullptr};       ///< injected radio, not owned
    DeviceDatas*        _pDatas {nullptr};      ///< injected device data, not owned
    SemaphoreHandle_t   _txMutex {nullptr};     ///< serialises the TX path (beginTx/TX/beginRx)
    bool                _started {false};       ///< start() done and not stopped
    frameCallback_t     _frameCallback {};      ///< registered by the app (optional)
}; // Casafan Class

