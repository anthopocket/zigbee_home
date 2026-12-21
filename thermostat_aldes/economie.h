#pragma once
// Coupe ce qui consomme pour rien sur la XIAO nRF52840 (Sense)
#include <hal/nrf_gpio.h>

static inline void economie_energie() {
  // 1) Memoire flash QSPI externe (P25Q16H) : commande "Deep Power-Down" (0xB9)
  const uint32_t CS = NRF_GPIO_PIN_MAP(0, 25), SCK = NRF_GPIO_PIN_MAP(0, 21);
  const uint32_t IO0 = NRF_GPIO_PIN_MAP(0, 20), IO2 = NRF_GPIO_PIN_MAP(0, 22), IO3 = NRF_GPIO_PIN_MAP(0, 23);
  nrf_gpio_cfg_output(CS);  nrf_gpio_pin_set(CS);
  nrf_gpio_cfg_output(IO2); nrf_gpio_pin_set(IO2);   // WP# inactif
  nrf_gpio_cfg_output(IO3); nrf_gpio_pin_set(IO3);   // HOLD# inactif
  nrf_gpio_cfg_output(SCK); nrf_gpio_pin_clear(SCK);
  nrf_gpio_cfg_output(IO0);
  nrf_gpio_pin_clear(CS);
  uint8_t cmd = 0xB9;
  for (int i = 7; i >= 0; i--) {
    nrf_gpio_pin_write(IO0, (cmd >> i) & 1);
    nrf_gpio_pin_set(SCK);
    nrf_gpio_pin_clear(SCK);
  }
  nrf_gpio_pin_set(CS);                // la flash dort ; CS reste a l'etat haut
  nrf_gpio_cfg_default(SCK);
  nrf_gpio_cfg_default(IO0);
  nrf_gpio_cfg_default(IO2);
  nrf_gpio_cfg_default(IO3);

  // 2) Capteur de mouvement et micro de la version Sense : alimentation coupee
  nrf_gpio_cfg_output(NRF_GPIO_PIN_MAP(1, 8));  nrf_gpio_pin_clear(NRF_GPIO_PIN_MAP(1, 8));   // IMU
  nrf_gpio_cfg_output(NRF_GPIO_PIN_MAP(1, 10)); nrf_gpio_pin_clear(NRF_GPIO_PIN_MAP(1, 10));  // micro
}
