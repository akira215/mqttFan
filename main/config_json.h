// json_data.h
#pragma once

#include <string_view>

// Two-step stringification macros
#define STRINGIFY_IMPL(x) #x
#define STRINGIFY(x) STRINGIFY_IMPL(x)

// Using R"json( ... )json" avoids conflicts if your JSON contains )"

// To be aligned with definition of deviceDatas.h
// Domestic hot water DHW
inline constexpr std::string_view JSON_DEVICE_CONFIG = R"json(
{
  "device": {
    "identifiers": ["Fan_01"],
    "name": "ESP Fan Manager",
    "manufacturer": "Akira Corp.",
    "model": "mqttFan"
  },
  "origin": {
    "name": "Fan_MQTT_Bridge",
    "sw_version": "1.0"
  },
  "availability": [
    {
      "topic": ")json" CONFIG_TOPIC_BASE R"json(status/online",
      "payload_available": "online",
      "payload_not_available": "offline"
    }
  ],
  "components": {
    "fan": {
      "platform": "fan",
      "name": "Living Room Fan",
      "unique_id": "living_room_fan_01",
      "state_topic": ")json" CONFIG_TOPIC_BASE R"json(fan/state",
      "command_topic": ")json" CONFIG_TOPIC_BASE R"json(fan/set",
      "payload_on": "ON",
      "payload_off": "OFF",
      "preset_mode_state_topic": ")json" CONFIG_TOPIC_BASE R"json(fan/speed/state",
      "preset_mode_command_topic": ")json" CONFIG_TOPIC_BASE R"json(fan/speed/set",
      "preset_modes": ["1", "2", "3", "4", "5", "6"],
      "direction_state_topic": ")json" CONFIG_TOPIC_BASE R"json(fan/direction/state",
      "direction_command_topic": ")json" CONFIG_TOPIC_BASE R"json(fan/direction/set"
    },
    "ipv6": {
      "platform": "sensor",
      "name": "IPv6 Address",
      "unique_id": "living_room_fan_01_ipv6",
      "state_topic": ")json" CONFIG_TOPIC_BASE R"json(status/ipv6",
      "entity_category": "diagnostic",
      "icon": "mdi:ip-network"
    }
  }
}
)json";

// Clean up helper macros
#undef STRINGIFY
#undef STRINGIFY_IMPL