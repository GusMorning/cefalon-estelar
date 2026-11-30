#pragma once

// Primera placa conectada: nodo 1 (nivel del embalse) con OLED.
// Región extraída de la configuración del UG63: AU915, subbanda 2.
#ifndef NODE_ID
#define NODE_ID 1
#endif
#ifndef ENABLE_LORAWAN
#define ENABLE_LORAWAN 1
#endif
#define LORAWAN_BAND_ID 6
#define LORAWAN_CHANNEL_MASK 0x0002 // RUI3: subbanda 2 (canales 8-15).
#define UPLINK_INTERVAL_MS 300000UL
#define OLED_I2C_ADDRESS 0x3C
#define OLED_BUTTON_NEXT_PIN PA0 // Pulsador normalmente abierto entre PA0 y GND.
#define OLED_BUTTON_PREV_PIN PA1 // Pulsador normalmente abierto entre PA1 y GND.

#if NODE_ID < 1 || NODE_ID > 5
#error "NODE_ID debe estar entre 1 y 5"
#endif
#if LORAWAN_BAND_ID > 12
#error "Configura LORAWAN_BAND_ID según el plan regional del UG63"
#endif
