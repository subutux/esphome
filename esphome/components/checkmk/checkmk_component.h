#pragma once

#include <memory>
#include <string>
#include <vector>
#include <cstdint>
#include "esphome/components/sensor/sensor.h"
#include "esphome/core/component.h"
#include "esphome/components/socket/socket.h"

namespace esphome {
namespace checkmk_component {
  const std::string TEMPERATURE = "temperature";
  const std::string HUMIDITY = "humidity";
class CheckMKComponent : public Component {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  void on_shutdown() override;

  float get_setup_priority() const override { return esphome::setup_priority::AFTER_WIFI; }

  void set_port(uint16_t port) { this->port_ = port; }
  int get_client_count() { return this->clients_.size(); }

  void register_sensor(const char *name, esphome::sensor::Sensor *sensor);

 protected:
  void accept_();
  void write_();
  void close_();
  void render_();
  struct Client {
    Client(std::unique_ptr<esphome::socket::Socket> socket, std::string identifier);

    std::unique_ptr<esphome::socket::Socket> socket{nullptr};
    std::string identifier{};
    bool disconnected{false};
    bool data_sent{false};
  };

  using sensor_type_t = enum { TYPE_SENSOR };
  using sensors_t = struct {
    const char *name;
    sensor_type_t type;
    union {
      // #ifdef USE_SENSOR
      esphome::sensor::Sensor *sensor;
      // #endif
    };
  };



  std::vector<sensors_t> sensors_;

  std::string rendered_output_{};

  uint16_t port_{6556};

  std::unique_ptr<socket::Socket> socket_{};

  std::vector<Client> clients_{};

  char device_name_{};
};

}  // namespace checkmk_component
}  // namespace esphome
