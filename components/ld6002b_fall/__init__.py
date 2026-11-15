import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor, select, sensor, text_sensor
from esphome.const import CONF_ID

AUTO_LOAD = ["binary_sensor", "text_sensor"]
DEPENDENCIES = ["ld6002b", "select", "sensor"]

CONF_TARGET_COUNT = "target_count"
CONF_INSTALLATION_MODE = "installation_mode"
CONF_TARGETS = "targets"
CONF_MOUNTING_HEIGHT = "mounting_height_m"
CONF_LOW_HEIGHT = "low_height_m"
CONF_FALL_HOLD = "fall_hold"
CONF_GROUND_HOLD = "ground_hold"
CONF_POSSIBLE_FALL = "possible_fall"
CONF_PROLONGED_LOW = "prolonged_low"
CONF_STATUS = "status"

ns = cg.esphome_ns.namespace("ld6002b_fall")
FallComponent = ns.class_("FallComponent", cg.Component)

TARGET_SCHEMA = cv.Schema(
    {cv.Required(axis): cv.use_id(sensor.Sensor) for axis in ("x", "y", "z")}
)


def validate_geometry(config):
    height = config[CONF_MOUNTING_HEIGHT]
    if 0 < height < 0.5:
        raise cv.Invalid("Enter zero (unset) or a mounting height of at least 0.5 m", path=[CONF_MOUNTING_HEIGHT])
    if height != 0 and height <= config[CONF_LOW_HEIGHT] + 0.18:
        raise cv.Invalid("Mounting height must exceed the low threshold by more than 0.18 m", path=[CONF_MOUNTING_HEIGHT])
    for key in (CONF_FALL_HOLD, CONF_GROUND_HOLD):
        if not 0 < config[key].total_milliseconds <= 3600000:
            raise cv.Invalid("Hold time must be greater than zero and at most one hour", path=[key])
    return config


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(FallComponent),
            cv.Required(CONF_TARGET_COUNT): cv.use_id(sensor.Sensor),
            cv.Required(CONF_INSTALLATION_MODE): cv.use_id(select.Select),
            cv.Required(CONF_TARGETS): cv.All(
                cv.ensure_list(TARGET_SCHEMA), cv.Length(min=1, max=3)
            ),
            cv.Required(CONF_MOUNTING_HEIGHT): cv.float_range(min=0, max=10),
            cv.Optional(CONF_LOW_HEIGHT, default=0.42): cv.float_range(min=0.1, max=1),
            cv.Optional(CONF_FALL_HOLD, default="5s"): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_GROUND_HOLD, default="10s"): cv.positive_time_period_milliseconds,
            cv.Required(CONF_POSSIBLE_FALL): binary_sensor.binary_sensor_schema(),
            cv.Required(CONF_PROLONGED_LOW): binary_sensor.binary_sensor_schema(),
            cv.Optional(CONF_STATUS): text_sensor.text_sensor_schema(),
        }
    ).extend(cv.COMPONENT_SCHEMA),
    validate_geometry,
)


async def to_code(config):
    var = cg.new_Pvariable(
        config[CONF_ID],
        config[CONF_MOUNTING_HEIGHT],
        config[CONF_LOW_HEIGHT],
        config[CONF_FALL_HOLD].total_milliseconds,
        config[CONF_GROUND_HOLD].total_milliseconds,
    )
    await cg.register_component(var, config)
    count = await cg.get_variable(config[CONF_TARGET_COUNT])
    installation = await cg.get_variable(config[CONF_INSTALLATION_MODE])
    cg.add(var.set_inputs(count, installation))
    for slot, target in enumerate(config[CONF_TARGETS]):
        axes = [await cg.get_variable(target[axis]) for axis in ("x", "y", "z")]
        cg.add(var.set_target(slot, *axes))
    possible = await binary_sensor.new_binary_sensor(config[CONF_POSSIBLE_FALL])
    low = await binary_sensor.new_binary_sensor(config[CONF_PROLONGED_LOW])
    cg.add(var.set_outputs(possible, low))
    if status := config.get(CONF_STATUS):
        cg.add(var.set_status(await text_sensor.new_text_sensor(status)))
