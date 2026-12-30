set(SOURCES main.cpp
            casafan.cpp)

idf_component_register(SRCS ${SOURCES}
                    INCLUDE_DIRS .
                    REQUIRES cppgpio mqttClient thread esp_netif cc1101)
