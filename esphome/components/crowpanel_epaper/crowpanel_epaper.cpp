#include "crowpanel_epaper.h"

#include "esphome/core/application.h"
#include "esphome/core/log.h"

namespace esphome {
namespace crowpanel_epaper {

static const char *const TAG = "crowpanel_epaper";

/* Elecrow's GC waveform LUTs.
 *
 * These are new-value-only: W->W is byte-identical to B->W, and W->B to B->B.
 * The waveform therefore does not depend on the old-data plane, which is what
 * makes filling 0x10 with white in update() safe whatever is on the glass. */
static const uint8_t LUT_VCOM_GC[42] = {
    0x01, 0x14, 0x0A, 0x14, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const uint8_t LUT_WW_GC[42] = {
    0x01, 0x54, 0x0A, 0x94, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const uint8_t LUT_BW_GC[42] = {
    0x01, 0x54, 0x0A, 0x94, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const uint8_t LUT_WB_GC[42] = {
    0x01, 0x94, 0x0A, 0x54, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
static const uint8_t LUT_BB_GC[42] = {
    0x01, 0x94, 0x0A, 0x54, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

// ------------------------------------------------------------------ bus

void CrowpanelEPaper::command_(uint8_t value) {
  this->dc_pin_->digital_write(false);
  this->enable();
  this->write_byte(value);
  this->disable();
  this->dc_pin_->digital_write(true);
}

void CrowpanelEPaper::data_(uint8_t value) {
  this->dc_pin_->digital_write(true);
  this->enable();
  this->write_byte(value);
  this->disable();
}

// Whole plane in one transfer: DC and CS are asserted once, not per byte.
void CrowpanelEPaper::write_bytes_(const uint8_t *data, uint32_t length) {
  this->dc_pin_->digital_write(true);
  this->enable();
  this->write_array(data, length);
  this->disable();
}

void CrowpanelEPaper::fill_bytes_(uint8_t value, uint32_t length) {
  uint8_t chunk[64];
  memset(chunk, value, sizeof(chunk));
  this->dc_pin_->digital_write(true);
  this->enable();
  while (length > 0) {
    const uint32_t n = length > sizeof(chunk) ? sizeof(chunk) : length;
    this->write_array(chunk, n);
    length -= n;
  }
  this->disable();
}

bool CrowpanelEPaper::wait_until_idle_() {
  if (this->busy_pin_ == nullptr)
    return true;
  const uint32_t start = millis();
  while (this->busy_pin_->digital_read()) {
    if (millis() - start > 8000) {
      ESP_LOGE(TAG, "busy timeout after %ums", (unsigned) (millis() - start));
      return false;
    }
    App.feed_wdt();
    delay(1);
  }
  return true;
}

// ------------------------------------------------------------------ panel

void CrowpanelEPaper::reset_() {
  if (this->reset_pin_ == nullptr)
    return;
  this->reset_pin_->digital_write(true);
  delay(5);
  this->reset_pin_->digital_write(false);
  delay(20);
  this->reset_pin_->digital_write(true);
  delay(20);
}

// Elecrow's initialisation sequence for this panel.
void CrowpanelEPaper::init_panel_() {
  this->command_(0x00);  // panel setting: LUT from register
  this->data_(0x3F);
  this->data_(0x4D);

  this->command_(0x01);  // power setting
  this->data_(0x03);
  this->data_(0x10);
  this->data_(0x3F);  // VDH
  this->data_(0x3F);  // VDL
  this->data_(0x03);

  this->command_(0x06);  // booster soft start
  this->data_(0x96);
  this->data_(0x96);
  this->data_(0x29);

  this->command_(0x30);  // PLL control
  this->data_(0x09);

  this->command_(0x61);  // resolution: 400 x 300
  this->data_(0x01);
  this->data_(0x90);
  this->data_(0x01);
  this->data_(0x2C);

  this->command_(0x82);  // VCOM DC
  this->data_(0x05);

  this->command_(0x50);  // VCOM and data interval
  this->data_(0x97);

  this->command_(0x60);  // TCON
  this->data_(0x22);

  this->command_(0xE3);  // power saving
  this->data_(0x88);
}

void CrowpanelEPaper::write_luts_() {
  this->command_(0x20);
  this->write_bytes_(LUT_VCOM_GC, sizeof(LUT_VCOM_GC));
  this->command_(0x21);
  this->write_bytes_(LUT_WW_GC, sizeof(LUT_WW_GC));
  this->command_(0x22);
  this->write_bytes_(LUT_BW_GC, sizeof(LUT_BW_GC));
  this->command_(0x23);
  this->write_bytes_(LUT_WB_GC, sizeof(LUT_WB_GC));
  this->command_(0x24);
  this->write_bytes_(LUT_BB_GC, sizeof(LUT_BB_GC));
}

void CrowpanelEPaper::panel_sleep_() {
  this->command_(0x07);
  this->data_(0xA5);
  delay(50);
}

// ------------------------------------------------------------------ api

void CrowpanelEPaper::setup() {
  // Both rails must be high before anything is clocked in. GPIO 7 alone
  // brings the controller up far enough to answer a power-on handshake and
  // then stalls every refresh.
  for (auto *pin : this->power_pins_) {
    pin->setup();
    pin->digital_write(true);
  }
  if (!this->power_pins_.empty())
    delay(300);  // let the rails settle before the controller sees a clock

  this->init_internal_(this->get_buffer_length_());
  if (this->dc_pin_ != nullptr)
    this->dc_pin_->setup();
  if (this->reset_pin_ != nullptr)
    this->reset_pin_->setup();
  if (this->busy_pin_ != nullptr)
    this->busy_pin_->setup();
  this->spi_setup();

  this->reset_();
}

void CrowpanelEPaper::update() {
  this->do_update_();

  const uint32_t t0 = millis();
  this->reset_();
  delay(20);
  this->init_panel_();
  delay(20);

  // Set the old-data plane explicitly: a reset leaves 0x10 undefined, and the
  // refresh transitions out of whatever it holds.
  this->command_(0x10);
  this->fill_bytes_(0xFF, this->get_buffer_length_());

  this->command_(0x50);
  this->data_(0xD7);

  this->command_(0x13);
  this->write_bytes_(this->buffer_, this->get_buffer_length_());

  this->write_luts_();

  this->command_(0x17);  // AUTO: power on -> refresh -> power off
  this->data_(0xA5);
  this->wait_until_idle_();

  // BUSY drops well before the panel stops painting, so hold here too. Losing
  // the rails mid-refresh leaves the image inverted, and the panel is
  // bistable, so it stays that way until the next wake.
  if (this->settle_ms_ > 0) {
    const uint32_t elapsed = millis() - t0;
    if (elapsed < this->settle_ms_) {
      const uint32_t remaining = this->settle_ms_ - elapsed;
      for (uint32_t i = 0; i < remaining; i += 50) {
        App.feed_wdt();
        delay(50);
      }
    }
  }

  this->panel_sleep_();
  ESP_LOGD(TAG, "refresh complete in %ums", (unsigned) (millis() - t0));
}

void CrowpanelEPaper::fill(Color color) {
  // Bit set = white, matching the panel's own convention.
  const uint8_t v = color.is_on() ? 0x00 : 0xFF;
  for (uint32_t i = 0; i < this->get_buffer_length_(); i++)
    this->buffer_[i] = v;
}

void HOT CrowpanelEPaper::draw_absolute_pixel_internal(int x, int y, Color color) {
  if (x >= this->get_width_internal() || y >= this->get_height_internal() || x < 0 || y < 0)
    return;
  const uint32_t pos = (x + y * this->get_width_internal()) / 8u;
  const uint8_t subpos = x & 0x07;
  if (color.is_on()) {
    this->buffer_[pos] &= ~(0x80 >> subpos);
  } else {
    this->buffer_[pos] |= 0x80 >> subpos;
  }
}

void CrowpanelEPaper::dump_config() {
  LOG_DISPLAY("", "CrowPanel e-Paper", this);
  ESP_LOGCONFIG(TAG, "  Model: Elecrow CrowPanel 4.2(E), UC8176, 400x300");
  LOG_PIN("  Reset Pin: ", this->reset_pin_);
  LOG_PIN("  DC Pin: ", this->dc_pin_);
  LOG_PIN("  Busy Pin: ", this->busy_pin_);
  for (auto *pin : this->power_pins_)
    LOG_PIN("  Power Pin: ", pin);
  ESP_LOGCONFIG(TAG, "  Settle time: %ums", (unsigned) this->settle_ms_);
  LOG_UPDATE_INTERVAL(this);
}

}  // namespace crowpanel_epaper
}  // namespace esphome
