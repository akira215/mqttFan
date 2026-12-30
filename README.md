# mqttFan

This device allow to interface Casafan to Home Assistant using Thread Network

## Functions

 * Connection to MQTT broker using OpenThread Network
 * Connection to Casafan Fan using 433MHz radio
 * OTA software update
 * Send configuration message to Home Assistant  

## Build Instructions

The embedded software required `esp-ash-components`:

```
git submodule add https://github.com/akira215/esp-ash-components.git components
```

Create a partition.csv for zigbee and configure menuconfig with custom partition table (shall be done by default)

## Configuration

Provide a `sdkconfig.secret` files for your Mqtt credentials and thread active tvl dataset:

```
CONFIG_MQTT_BROKER_URL="mqtt://[fde4:......]"

CONFIG_MQTT_USERNAME="user-mqtt"
CONFIG_MQTT_PASSWORD="mqttpassword"

# OpenThread
CONFIG_TARGET_THREAD_TLV="0e080000......."
```


## MQTT message
```json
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
```

## Expected MQTT Payloads (ESP ↔ Home Assistant)

To keep Home Assistant synchronized when the device detects physical changes, publish these exact payloads to the */state topics (ideally with retain = true):

| **Feature** | **Command Topic (HA → ESP)** | **State Topic (ESP → HA)** | **Expected Payloads** |
| :--- | :--- | :--- | :--- |
| **Power** | `.../fan/set` | `.../fan/state` | `"ON"` or `"OFF"` |
| **Speed (1–6)** | `.../fan/speed/set` | `.../fan/speed/state` | `"1"`, `"2"`, `"3"`, `"4"`, `"5"`, or `"6"` |
| **Direction** | `.../fan/direction/set` | `.../fan/direction/state` | `"forward"` or `"reverse"` |

### Important Note on Direction Payloads

* Home Assistant's MQTT Fan integration hardcodes direction payloads to "forward" and "reverse" (there are no payload_direction_* options to override them natively).

* In your ESP firmware, map "forward" to downward (summer cooling breeze) and "reverse" to upward (winter air circulation).


## IPv6 diagnostic and OTA

Device IPV6 is transmitted to MQTT broker via `.../status/ipv6`, with `retain = true` to get it at anytime. IPv6 is advertised by the ESP device on:

* `IP_EVENT_GOT_IP6`: Whenever the ESP acquires a new IPv6 address or its DHCPv6/SLAAC address changes.

* `MQTT_EVENT_CONNECTED` : Whenever the ESP connects (or reconnects after a broker restart) to the MQTT broker.

This cover every restart scenario:

* Home Assistant restarts (Broker stays up): The broker already holds the retained message and sends it straight to Home Assistant.

* MQTT Broker restarts (e.g., full server reboot): Your ESP loses its TCP connection, automatically reconnects, triggers MQTT_EVENT_CONNECTED, and immediately re-publishes its discovery config and current IPv6 address with retain = true.

* ESP reboots: It gets its IP (IP_EVENT_GOT_IP6), connects to MQTT (MQTT_EVENT_CONNECTED), and publishes the fresh IP.


## Install



## Credits

 * [matyaash on Homeassistant community forum](https://community.home-assistant.io/t/esphome-casafan-eco-plano-ii-ceiling-fan-rf-control/1023015)