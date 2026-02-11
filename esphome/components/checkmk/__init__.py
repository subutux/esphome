import esphome.codegen as cg
from esphome.components import sensor, socket
import esphome.config_validation as cv
from esphome.const import (
    CONF_HUMIDITY,
    CONF_ID,
    CONF_NAME,
    CONF_PORT,
    CONF_SENSORS,
    CONF_TEMPERATURE,
    CONF_TYPE,
)

AUTO_LOAD = ["socket"]

DEPENDENCIES = ["network", "sensor"]


CONFIG_SENSORS_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_ID): cv.use_id(sensor.Sensor),
        cv.Optional(CONF_NAME): cv.string_strict,
    }
)

checkmk_component_ns = cg.esphome_ns.namespace("checkmk_component")
CheckMKComponent = checkmk_component_ns.class_("CheckMKComponent", cg.Component)


def _consume_sockets(config):
    """Register socket needs for this component."""
    # Example: 1 listening socket + 1 concurrent client connection
    socket.consume_sockets(2, "checkmk_component")(config)
    return config


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(CheckMKComponent),
            cv.Optional(CONF_PORT): cv.port,
            cv.Required(key=CONF_SENSORS): cv.ensure_list(CONFIG_SENSORS_SCHEMA),
        }
    ).extend(cv.COMPONENT_SCHEMA),
    _consume_sockets,
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    if CONF_PORT in config:
        cg.add(var.set_port(config[CONF_PORT]))

    for sensor_cfg in config.get(CONF_SENSORS, []):
        s = await cg.get_variable(sensor_cfg[CONF_ID])
        name = sensor_cfg.get(CONF_NAME, "")
        cg.add(var.register_sensor(name, s))

    await cg.register_component(var, config)
