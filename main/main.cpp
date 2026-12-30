#include "main.h"

#include "sdkconfig.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "config_json.h"
#include "esp_netif_sntp.h"

#include <esp_log.h>

static const char *TAG = "MainApp";

GpioOutput Main::_led { (gpio_num_t)CONFIG_PIN_LED };
DeviceDatas Main::_deviceDatas{};

Main App;


Main::Main()
{
    // Setting the log level for each module
    esp_log_level_set("MainApp", ESP_LOG_VERBOSE);  // Put verbose to check available stack
    esp_log_level_set("MqttClient", ESP_LOG_DEBUG);
    esp_log_level_set("CC1101", ESP_LOG_ERROR);
    esp_log_level_set("Casafan", ESP_LOG_VERBOSE);
    _led.on();
}

void Main::setup(void)
{
    ESP_LOGI(TAG,"---------- Starting App V0.1----------");

    // Thread Network (mqtt iniitialized after thread connection is ok)
    _thread = new Thread();
    _thread->registerHandler(&Main::threadEvent, this);
    _thread->init();
    
    // Radio (CC1101 component): every pin and RF setting comes from Kconfig
    _com = new Cc1101();
    ESP_ERROR_CHECK(_com->init());
    ESP_ERROR_CHECK(_com->loadRadioProfile());

    // CasaFan command layer: hooks the radio (raw callback + RX/TX) and keeps the address
    _fan = new Casafan(_com, &_deviceDatas);
    ESP_ERROR_CHECK(_fan->start());

}

void  Main::threadEvent(esp_openthread_event_t eventId)
{
   if (eventId == OPENTHREAD_EVENT_GOT_IP6) {
        bool first = true;
        if(_mqtt)
            first = false;

        if(first)
            _mqtt = new MqttClient();
        
        
        _mqtt->stop();    
        _mqtt->start();

        if(first){
            _mqtt->registerConnectionHandler(&Main::onMqttConnection, this);
            _mqtt->registerDataHandler(&Main::onMqttData, this);
        }

        // Transmit ipv6 QoS = 2, retain = true
        _mqtt->enqueueData(std::string(CONFIG_TOPIC_BASE) + "status/ipv6", 
                    _thread->getIpv6(), 2, 1);

    } else if (eventId == OPENTHREAD_EVENT_SET_DNS_SERVER) {
        ESP_LOGI(TAG, "Thread event set DNS server");
    }
   
}

void Main::onMqttConnection(bool connected, int res)
{
    if (connected) {
        ESP_LOGI(TAG, "MQTT Connected. Session present: %d", res);

        // send config message
        // Construct std::string from the string_view
        std::string jsonData(JSON_DEVICE_CONFIG);

        ESP_LOGI(TAG, "Sending %zu bytes of JSON", jsonData.size());
        _mqtt->enqueueData("homeassistant/device/Fan_01/config", jsonData, 1, 1); // retain

        // Mark device as online
        _mqtt->enqueueData(CONFIG_TOPIC_BASE "status/online", "online", 1, 1); // retain

        // Transmit ipv6 QoS = 2, retain = true
        _mqtt->enqueueData(std::string(CONFIG_TOPIC_BASE) + "status/ipv6", 
                    _thread->getIpv6(), 2, 1);

        _mqtt->subscribeTopic(CONFIG_TOPIC_BASE "fan/set" , 2);
        _mqtt->subscribeTopic(CONFIG_TOPIC_BASE "fan/speed/set" , 2);
        _mqtt->subscribeTopic(CONFIG_TOPIC_BASE "fan/direction/set" , 2);

        _fan->registerFrameHandler(&Main::onCasaFanChange, this);
       
        _fan->setDefaultState(); // send initial state to mqtt broker may be wrong !

    } else {
        ESP_LOGW(TAG, "MQTT Disconnected. Error type: %d", res);
        _led.on();
    }
}

void Main::onMqttData(int msg_id, const std::string& topic, const std::string& data)
{
   
    if (topic == (CONFIG_TOPIC_BASE "fan/set") ) {
        if(_fan)
           _fan->setSpeed(data == "ON" ? 1 : 0); 
    } else if (topic == (CONFIG_TOPIC_BASE "fan/speed/set") ) {
        if(_fan)
            _fan->setSpeed(std::stoi(data));
    } else if (topic == (CONFIG_TOPIC_BASE "fan/direction/set") ) {
        if(_fan)
            _fan->setDirection(data == "forward" ? true : false);
    } else {
        ESP_LOGW(TAG, "MQTT Data received not catched. Message ID: %d, Topic: %s, Data: %s", 
                                                        msg_id, topic.c_str(), data.c_str());
    }
}

void Main::onCasaFanChange()
{
    _led.on();
}

void Main::run(void)
{
    if (!_mqtt || !_mqtt->isConnected()) {
        // to avoid triggering the timer before mqtt connect
        vTaskDelay(pdMS_TO_TICKS(2000));
        return;
    }

    size_t count = 0;
    // get all the data to be reported, locking the mutex
    _deviceDatas.forEach([&](DataKey key, IData& item) {
        if (item.isReportable()) {
            //ESP_LOGW("datas", "Key %zu is reportable", static_cast<size_t>(key));
            _messages[count++] = {item.getTopic(), item.getValue(), 
                                                item.getQos(), item.getRetain()};
        } 
    });

    // Send all data to mqtt
    for (size_t i = 0; i < count; ++i) {
        _mqtt->enqueueData(std::string(CONFIG_TOPIC_BASE) + _messages[i].topic, 
                    _messages[i].payload, _messages[i].qos, _messages[i].retain);
    }
    _led.off();
    
    vTaskDelay(pdMS_TO_TICKS(1000)); // let time to reset watchdog
}


extern "C" void app_main(void)
{
    App.setup();

    while (true)
    {
        App.run();
    }    

    //should not reach here
}


