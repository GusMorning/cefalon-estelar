# Firmware RAK3172-E · laboratorio Alto Verde

Firmware separado para cinco perfiles RAK3172 con lecturas sintéticas. Los perfiles RAK 1 y RAK 4 manejan una OLED SSD1306. La configuración local del proyecto tiene LoRaWAN habilitado. Para unir una placa al servidor, registra primero el dispositivo en ChirpStack y prepara sus credenciales OTAA.

Las tres placas con pantalla circular usan los perfiles P2P de [Cefalón](../../docs/cefalon.md). Los perfiles de esta página corresponden a la integración con UG63 y ChirpStack.

## Perfiles

| `NODE_ID` | Rol | Valor transmitido |
|---:|---|---|
| 1 | Nivel del embalse | porcentaje × 100; inicia en 64.00 % |
| 2 | Nivel aguas abajo | centímetros; inicia en 380 cm |
| 3 | Caudal de entrada | m³/s × 100; inicia en 18.40 m³/s |
| 4 | Posición de compuerta virtual | porcentaje × 100; inicia en 0 % |
| 5 | Nivel redundante | porcentaje × 100; inicia en 63.00 % |

El paquete de aplicación de 7 bytes usa FPort 10: `[versión, nodo, rol, valor_hi, valor_lo, secuencia_hi, secuencia_lo]`. La lectura cambia ligeramente para demostrar telemetría. No usa pines ni controla relés, motores o compuertas.

## OLED para RAK 1 y RAK 4

En RAK3172-E, OLED GND → J12 pin 1, SCK/SCL → pin 2 (PA12), SDA → pin 3 (PA11), VDD → pin 4 (3,3 V). El firmware presupone SSD1306 128×64 e intenta 0x3C/0x3D. Para navegar las tres pantallas, conecta un pulsador normalmente abierto entre **PA0 y GND** (siguiente) y otro entre **PA1 y GND** (anterior); el firmware activa `INPUT_PULLUP` y aplica debounce. No uses BOOT ni RST como botones de navegación. RAK 2, 3 y 5 no inicializan OLED.

## Preparar credenciales y región

La documentación entregada confirma AU915, `au915_1`, subbanda 2 (canales 8–15). El perfil RUI3 usa banda 6 y máscara `0x0002` para esa subbanda, siguiendo el ejemplo oficial RAK ([guía OTAA RAK3172](https://docs.rakwireless.com/product-categories/wisduo/rak3172-module/standalone-lorawan-end-device/)).

El ZIP trae credenciales de un kit RA-08H, no de estos RAK3172. No reutilices su DevEUI ni AppKey. Para cada RAK, registra un dispositivo distinto en ChirpStack usando su DevEUI único y genera AppKey propia. Después copia `secrets.example.h` como `secrets.h` y añade ahí las credenciales; no las compartas en chat ni publiques el archivo. Cambia `ENABLE_LORAWAN` a `1` solo cuando estén listos esos registros y sus claves.

No reutilices la misma AppKey entre nodos ni publiques `secrets.h`; está incluido en el `.gitignore`.

## Compilar, cargar y observar

El `platformio.ini` de la raíz prepara cinco perfiles con el BSP RUI3. Los perfiles OLED usan las bibliotecas SSD1306 y GFX del almacén global.

```powershell
pio run -e rak1_oled -e rak2 -e rak3 -e rak4_oled -e rak5
```

Para cargar cada perfil, sustituye el puerto por el que muestre `pio device list` en tu PC:

```powershell
pio run -e rak1_oled -t upload --upload-port COM21
pio run -e rak2 -t upload --upload-port COM13
pio run -e rak4_oled -t upload --upload-port COM22
pio device monitor -p COM21 -b 115200
pio device monitor -p COM13 -b 115200
pio device monitor -p COM22 -b 115200
```

Los puertos de ejemplo vienen de la prueba OLED anterior. Comprueba la asignación actual antes de cargar. El sketch inicia el puerto de depuración a 115200 en modo AT de RUI3, por lo que puedes usar SPE para observar el arranque. La carga sustituye la aplicación que está corriendo en la placa. El perfil habilitado intenta el join con la región, máscara y credenciales configuradas.

## Estado actual

`node_config.h` tiene AU915/subbanda 2 y `ENABLE_LORAWAN 1`. Hay una plantilla `secrets.example.h` para preparar las credenciales. Los archivos con credenciales reales y el registro privado de altas se conservan fuera de la documentación compartida. El control de compuerta de Alto Verde es virtual. Los pulsadores OLED usan PA0 y PA1 como se describe arriba.
