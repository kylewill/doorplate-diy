import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import (
    CONF_BUSY_PIN,
    CONF_DC_PIN,
    CONF_ID,
    CONF_LAMBDA,
    CONF_PAGES,
    CONF_RESET_PIN,
)

from esphome import pins
from esphome.components import display, spi

CONF_POWER_PINS = "power_pins"
CONF_SETTLE_TIME = "settle_time"

DEPENDENCIES = ["spi"]

crowpanel_epaper_ns = cg.esphome_ns.namespace("crowpanel_epaper")
CrowpanelEPaper = crowpanel_epaper_ns.class_(
    "CrowpanelEPaper", cg.PollingComponent, spi.SPIDevice, display.DisplayBuffer
)

CONFIG_SCHEMA = cv.All(
    display.FULL_DISPLAY_SCHEMA.extend(
        {
            cv.GenerateID(): cv.declare_id(CrowpanelEPaper),
            cv.Required(CONF_DC_PIN): pins.gpio_output_pin_schema,
            cv.Required(CONF_RESET_PIN): pins.gpio_output_pin_schema,
            cv.Required(CONF_BUSY_PIN): pins.gpio_input_pin_schema,
            # Display power and board power. Both must be high or every
            # refresh stalls.
            cv.Optional(CONF_POWER_PINS, default=[]): cv.ensure_list(pins.gpio_output_pin_schema),
            # Held after the refresh before the rails may drop.
            cv.Optional(CONF_SETTLE_TIME, default="3s"): cv.positive_time_period_milliseconds,
        }
    )
    .extend(cv.polling_component_schema("never"))
    .extend(spi.spi_device_schema()),
    cv.has_at_most_one_key(CONF_PAGES, CONF_LAMBDA),
)

FINAL_VALIDATE_SCHEMA = spi.final_validate_device_schema(
    "crowpanel_epaper", require_miso=False, require_mosi=True
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await display.register_display(var, config)
    await spi.register_spi_device(var, config)

    dc = await cg.gpio_pin_expression(config[CONF_DC_PIN])
    cg.add(var.set_dc_pin(dc))
    reset = await cg.gpio_pin_expression(config[CONF_RESET_PIN])
    cg.add(var.set_reset_pin(reset))
    busy = await cg.gpio_pin_expression(config[CONF_BUSY_PIN])
    cg.add(var.set_busy_pin(busy))

    for conf in config[CONF_POWER_PINS]:
        pin = await cg.gpio_pin_expression(conf)
        cg.add(var.add_power_pin(pin))

    cg.add(var.set_settle_time(config[CONF_SETTLE_TIME]))

    if CONF_LAMBDA in config:
        lambda_ = await cg.process_lambda(
            config[CONF_LAMBDA], [(display.DisplayRef, "it")], return_type=cg.void
        )
        cg.add(var.set_writer(lambda_))
