#pragma once

#include <vector>

#include "esphome/components/display/display_buffer.h"
#include "esphome/components/spi/spi.h"
#include "esphome/core/component.h"

namespace esphome {
namespace crowpanel_epaper {

/* Elecrow CrowPanel ESP32 Display 4.2(E) — 400x300 mono, UC8176.
 *
 * ESPHome's stock waveshare_epaper models target the same controller family
 * but under-drive this panel: black reaches black and white never clears.
 * This carries Elecrow's own register sequence and GC waveform LUTs.
 *
 * The component owns the two power rails and the post-refresh settle, so a
 * board profile only has to name pins.
 */
class CrowpanelEPaper : public display::DisplayBuffer,
                        public spi::SPIDevice<spi::BIT_ORDER_MSB_FIRST, spi::CLOCK_POLARITY_LOW,
                                              spi::CLOCK_PHASE_LEADING, spi::DATA_RATE_20MHZ> {
 public:
  void set_dc_pin(GPIOPin *pin) { this->dc_pin_ = pin; }
  void set_reset_pin(GPIOPin *pin) { this->reset_pin_ = pin; }
  void set_busy_pin(GPIOPin *pin) { this->busy_pin_ = pin; }
  void add_power_pin(GPIOPin *pin) { this->power_pins_.push_back(pin); }
  void set_settle_time(uint32_t ms) { this->settle_ms_ = ms; }

  void setup() override;
  void update() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::PROCESSOR; }

  void fill(Color color) override;
  display::DisplayType get_display_type() override { return display::DisplayType::DISPLAY_TYPE_BINARY; }

 protected:
  void draw_absolute_pixel_internal(int x, int y, Color color) override;
  int get_width_internal() override { return 400; }
  int get_height_internal() override { return 300; }
  uint32_t get_buffer_length_() { return this->get_width_internal() * this->get_height_internal() / 8u; }

  void command_(uint8_t value);
  void data_(uint8_t value);
  void write_bytes_(const uint8_t *data, uint32_t length);
  void fill_bytes_(uint8_t value, uint32_t length);

  void reset_();
  void init_panel_();
  void write_luts_();
  void panel_sleep_();
  bool wait_until_idle_();

  GPIOPin *dc_pin_{nullptr};
  GPIOPin *reset_pin_{nullptr};
  GPIOPin *busy_pin_{nullptr};
  std::vector<GPIOPin *> power_pins_;
  uint32_t settle_ms_{3000};
};

}  // namespace crowpanel_epaper
}  // namespace esphome
