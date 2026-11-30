#pragma once

// Copia este archivo como node_config.h y cambia estos valores antes de compilar.
// Plan del gateway documentado: AU915, au915_1, subbanda 2.
#define NODE_ID 1
#define ENABLE_LORAWAN 0 // Activa solo tras configurar región, máscara y OTAA.
#define LORAWAN_BAND_ID 6 // AU915.
#define LORAWAN_CHANNEL_MASK 0x0002 // Subbanda 2, canales 8-15 en el perfil RUI3.
#define UPLINK_INTERVAL_MS 300000UL // 5 min, telemetría de laboratorio.

#if NODE_ID < 1 || NODE_ID > 5
#error "NODE_ID debe estar entre 1 y 5"
#endif
#if LORAWAN_BAND_ID > 11
#error "Configura LORAWAN_BAND_ID según el plan regional del UG63"
#endif

// SSD1306 I2C habitual: intenta 0x3C y luego 0x3D. Solo RAK 1 y 4 usan OLED.
#define OLED_I2C_ADDRESS 0x3C
