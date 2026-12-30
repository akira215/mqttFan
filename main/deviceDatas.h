/*
  DeviceDatas
  Repository: https://github.com/akira215/esp-ash-components
  License: GNU GENERAL PUBLIC LICENSE Version 3, 29 June 2007
  Author: Akira Shimahara

  This class is application data structure. basically it is an array of 
  Values that are predermined at compile time, each driver should 
  populate it's own value, and the main loop should check and send
  all the reportable values. Thread safe, some method are here for convenience 
  to avoid locking single objects.

*/


#pragma once


#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "data.h"
#include <array>


// Define your keys as sequential integers starting at 0
enum class DataKey : size_t {
    power = 0,
    speed,
    direction,
    Count // Automatically tracks total number of keys
};

class DeviceDatas {

    // Single FreeRTOS mutex protecting all DeviceData members (~80 bytes RAM)
    mutable SemaphoreHandle_t mutex = nullptr;

public:
    // RAII Scoped Lock helper for safe multi-step operations
    class ScopedLock {
            SemaphoreHandle_t _handle;
        public:
            explicit ScopedLock(SemaphoreHandle_t m) : _handle(m) {
                if (_handle) xSemaphoreTake(_handle, portMAX_DELAY);
            }
            ~ScopedLock() {
                if (_handle) xSemaphoreGive(_handle);
            }
            ScopedLock(const ScopedLock&) = delete;
            ScopedLock& operator=(const ScopedLock&) = delete;
    };  

    DeviceDatas() {
        mutex = xSemaphoreCreateMutex();
    }

    ~DeviceDatas() {
        if (mutex) {
            vSemaphoreDelete(mutex);
        }
    }

    // Prevent accidental copying of mutex handle
    DeviceDatas(const DeviceDatas&) = delete;
    DeviceDatas& operator=(const DeviceDatas&) = delete;

    //  Concrete compile-time locked members (no heap allocation)
    // this should be aligned with the config definition of config_json.h
    // {std::string mqttTopic, int qos , int retain, int16_t minInterval, int16_t maxInterval , float delta }
    Data<std::string>   power       {"fan/state", 0, 0, 1};       // qos, retain, minInterval, maxInterval, delta
    Data<int>           speed       {"fan/speed/state", 0, 0, 1};      
    Data<std::string>   direction   {"fan/direction/state", 0, 0, 1};        

    
    // O(1) Direct-indexed array (order must match DataKey enum)
    static constexpr size_t kCount = static_cast<size_t>(DataKey::Count);
    const std::array<IData*, kCount> registry{{
        &power,
        &speed,
        &direction
    }};

private:
    // Instant O(1) lookup by enum key
    IData* get(DataKey key) const {
        const auto idx = static_cast<size_t>(key);
        return (idx < kCount) ? registry[idx] : nullptr;
    }

public:
    // Direct helper to update a value by enum key
    template <typename T>
    void setByKey(DataKey key, const T& val) {
        if (IData* item = get(key)) {
        
            ScopedLock lock(mutex);
            item->setValue(val);
            return;
        }
    }

    std::string getByKey(DataKey key) {
        if (IData* item = get(key)) {

            ScopedLock lock(mutex);
            return item->getValue();
        }
        return {};
    }

    // ========================================================================
    // Atomic Batch Access (For reading/writing multiple fields together)
    // ========================================================================
    template <typename Func>
    void withLock(Func&& callback) {
        ScopedLock lock(mutex);
        callback(*this);
    }


    // Thread-safe iteration over all registered entries
    template <typename Func>
    void forEach(Func&& callback) const {
        ScopedLock lock(mutex);
        for (size_t i = 0; i < kCount; ++i) {
            callback(static_cast<DataKey>(i), *registry[i]);
        }
    }
};
