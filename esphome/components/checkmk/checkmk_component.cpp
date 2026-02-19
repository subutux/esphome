#include "esphome/core/application.h"
#include "esphome/components/network/util.h"
#include "esphome/components/socket/socket.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/core/log.h"
#include "checkmk_component.h"
#include <algorithm>
#include <memory>
#include <string>
#include <cstring>
#include <cerrno>

namespace esphome {
namespace checkmk_component {

static const char *TAG = "checkmk_agent";

void CheckMKComponent::setup() {
  ESP_LOGCONFIG(TAG, "Setting up CheckMK Agent server...");

  struct sockaddr_in bind_addr;
  memset(&bind_addr, 0, sizeof(bind_addr));
  bind_addr.sin_family = AF_INET;
  bind_addr.sin_port = htons(this->port_);
  bind_addr.sin_addr.s_addr = ESPHOME_INADDR_ANY;

  this->socket_ = socket::socket(AF_INET, SOCK_STREAM, 0);

  if (!this->socket_) {
    ESP_LOGCONFIG(TAG, "Failed to create socket - errno: %d (%s)", errno, strerror(errno));
    return;
  }

  ESP_LOGCONFIG(TAG, "Opened up socket...");

  struct timeval timeout;
  timeout.tv_sec = 0;
  timeout.tv_usec = 20000;  // ESPHome recommends 20-30 ms max for timeouts

  ESP_LOGCONFIG(TAG, "timeout...");
  if (this->socket_->setsockopt(SOL_SOCKET, SO_RCVTIMEO, (char *) &timeout, sizeof(timeout)) != 0) {
    ESP_LOGCONFIG(TAG, "Failed to set socket receive timeout");
  }
  ESP_LOGCONFIG(TAG, "set socket options...");

  if (this->socket_->bind(reinterpret_cast<struct sockaddr *>(&bind_addr), sizeof(struct sockaddr_in)) != 0) {
    ESP_LOGCONFIG(TAG, "Failed to bind socket");
    return;
  }
  ESP_LOGCONFIG(TAG, "Binding socket...");
  if (this->socket_->listen(8) != 0) {
    ESP_LOGCONFIG(TAG, "Failed to listen on socket");
    return;
  }
  ESP_LOGCONFIG(TAG, "Listening on socket on device %s", "");

}

void CheckMKComponent::loop() {
  this->accept_();
  this->write_();
  this->close_();
}

void CheckMKComponent::dump_config() { ESP_LOGCONFIG(TAG, "CheckMK component"); }

void CheckMKComponent::register_sensor(const char *name, esphome::sensor::Sensor *sensor) {
  sensors_t s;
  name = (name != nullptr && name[0] != '\0') ? name : sensor->get_name().c_str();
  s.name = name;
  s.sensor = sensor;
  s.type = TYPE_SENSOR;
  this->sensors_.push_back(s);
}

void CheckMKComponent::accept_() {
  struct sockaddr_in client_addr;
  socklen_t client_addrlen = sizeof(struct sockaddr_in);
  std::unique_ptr<socket::Socket> socket =
      this->socket_->accept(reinterpret_cast<struct sockaddr *>(&client_addr), &client_addrlen);
  if (!socket)
    return;

  socket->setblocking(false);
  std::string c_ipaddr = inet_ntoa(client_addr.sin_addr);
  std::string c_port = std::to_string(client_addr.sin_port);
  std::string identifier = c_ipaddr.append(":").append(c_port);
  this->clients_.emplace_back(std::move(socket), identifier);
  ESP_LOGD(TAG, "New client connected from %s", identifier.c_str());
}

void CheckMKComponent::close_() {
  auto discriminator = [](const Client &client) { return client.disconnected; };
  this->clients_.erase(
    std::remove_if(this->clients_.begin(), this->clients_.end(), discriminator),
    this->clients_.end()
  );
}

void CheckMKComponent::render_() {
  this->rendered_output_ = "<<<check_mk_agent>>>\n";
  this->rendered_output_.append("AgentOS: ESPHome\n");
  this->rendered_output_.append("<<<labels>>>\n");
  this->rendered_output_.append(str_sprintf("{\"esphome/device\":\"%s\"}\n", esphome::App.get_name().c_str()));
  this->rendered_output_.append("<<<esphome:sep(124)>>>\n");
  for (sensors_t s : this->sensors_) {
    switch (s.type) {
      case TYPE_SENSOR:
        if (!s.sensor->has_state()) {
          continue;
        }

        ESP_LOGI(TAG, "sensor %s", s.sensor->get_name());
        this->rendered_output_.append(s.sensor->get_device_class_ref())
            .append("|")
            .append(s.name)
            .append("|")
            .append(to_string(s.sensor->state))
            .append("|")
            .append(s.sensor->get_unit_of_measurement_ref())
            .append("|")
            .append(s.sensor->get_device_class_ref())
            .append("|")
            .append(to_string(s.sensor->get_object_id_hash()))
            .append("|")
            .append(to_string(s.sensor->get_entity_category()))
            .append("\n");
    }
  }

  ESP_LOGD(TAG, "render_ %s", this->rendered_output_.c_str());
}

void CheckMKComponent::write_() {
  for (Client &client : this->clients_) {
    if (client.data_sent) {
      continue;
    }
    this->render_();
    const char *buf = this->rendered_output_.c_str();
    int len = strlen(buf);
    client.socket->write(buf, len);
    client.data_sent = true;
    client.disconnected = true;
  }
}

void CheckMKComponent::on_shutdown() {
  for (const Client &client : this->clients_) {
    client.socket->shutdown(SHUT_RDWR);
  }
}

CheckMKComponent::Client::Client(std::unique_ptr<esphome::socket::Socket> socket, std::string identifier)
    : socket(std::move(socket)), identifier{identifier} {}

}  // namespace checkmk_component
}  // namespace esphome
