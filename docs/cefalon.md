# Guía de Cefalón

[Volver al inicio](../README.md)

Cefalón es la parte física del proyecto Alto Verde. Los tres RAK3172‑Base forman una red local de balizas y muestran en su TFT la ruta que observan. El panel web de la represa y el firmware LoRaWAN son componentes independientes.

## Montaje

Por nodo se usa una placa RAK3172‑Base, una TFT circular GC9A01 de 1,28″ y 240 × 240, una antena LoRa y un cable USB de datos. Las tres TFT usan el mismo pinout y SPI por software.

| Pin de la TFT | Pin de RAK3172‑Base | Función |
| --- | --- | --- |
| VCC | 3V3, rotulado `3V` en el plano | Alimentación a 3,3 V |
| GND | GND | Tierra común |
| SCL | **PA5** | Reloj SPI |
| SDA | **PA4** | Datos SPI hacia la pantalla |
| CS | PA8 | Selección de pantalla |
| DC | PA7 | Selección de datos o comando |
| RST | PA15 | Reinicio de la TFT |

En este módulo, `SCL` y `SDA` son las etiquetas de **SPI**. El `RST` de la TFT va a **PA15**. El pin `RST` de la placa reinicia el RAK.

<details>
<summary>Ver el plano de referencia del montaje</summary>

![Plano RAK3172‑Base, GC9A01 y sensores previstos](img/pinout-rak3172-base.png)

El plano también incluye el BME280 y el MPU6050 como conexiones previstas. El firmware de Cefalón todavía no toma lecturas de esos sensores. La tabla anterior cubre el cableado TFT usado en las tres placas.

</details>

### Si la TFT se ilumina y queda negra

1. Desconecta el USB. Comprueba continuidad desde el pad de la TFT al pad del RAK. Empieza por **SCL → PA5** y **SDA → PA4**. Esos dos cables estaban invertidos en RAK 01 y corregirlos recuperó la imagen.
2. Revisa `CS → PA8`, `RST → PA15`, `DC → PA7` y la continuidad de `GND`. Con la placa encendida puedes medir unos **3,3 V** entre VCC y GND en la TFT.
3. Abre el puerto serie y envía `AT` y `ATC+ROUTE=?`. Si el nodo responde y sus pares lo reciben, el diagnóstico se centra en la TFT y sus conexiones.
4. Con ambas placas sin alimentación, intercambia la TFT con una que funcione. Si el negro se queda en la misma placa, revisa su cableado y sus soldaduras. Si se desplaza con la TFT, revisa el módulo intercambiado.

## Compilar y cargar

### Preparar PlatformIO una vez

Los paquetes y librerías están centralizados en el almacén global de PlatformIO, que aquí es `$env:USERPROFILE\.platformio`. En una instalación nueva, desde la raíz del proyecto, prepara RUI3 y las librerías compartidas.

~~~powershell
$env:PLATFORMIO_CACHE_DIR = 'C:\p'
pio pkg install -e tft_cefalon
pio pkg install --global -l 'adafruit/Adafruit GFX Library@1.13.0' -l 'adafruit/Adafruit BusIO@1.17.4' -l 'adafruit/Adafruit GC9A01A@1.2.0' -l 'adafruit/Adafruit SSD1306@2.5.18'
~~~

La caché corta evita el límite de rutas de Windows al extraer el paquete RUI3. Usa un entorno explícito de Cefalón al ejecutar `pio run`. El entorno predeterminado del proyecto pertenece al firmware LoRaWAN.

### Compilar los tres perfiles

~~~powershell
pio run -e tft_cefalon_01 -e tft_cefalon_02 -e tft_cefalon
~~~

Cada binario se genera en `.pio\build\<entorno>\firmware.bin` con la configuración predeterminada de PlatformIO. Cada perfil define un ID distinto. El entorno `tft_gc9a01` corresponde a la prueba anterior de pantalla.

### Cargar por USB

Lista los dispositivos antes de escribir y cierra la conexión en SPE o en cualquier monitor que tenga abierto el puerto.

~~~powershell
pio device list
~~~

Ejecuta la línea del módulo que vas a cargar. La tabla usa los puertos vistos en este banco.

| Módulo | Comando |
| --- | --- |
| RAK 01 · COM21 | `pio run -e tft_cefalon_01 -t upload --upload-port COM21` |
| RAK 02 · COM13 | `pio run -e tft_cefalon_02 -t upload --upload-port COM13` |
| RAK 03 · COM22 | `pio run -e tft_cefalon -t upload --upload-port COM22` |

La carga de aplicación usa el bootloader RAK por YMODEM. Si el cargador no entra por sí solo, abre **el puerto correcto** a 115200, comprueba `AT → OK` y envía `AT+BOOT`. Tras ver `<BOOT MODE>`, cierra el monitor y vuelve a ejecutar el comando de carga. Espera `Upgrade Complete` y comprueba `AT` o `ATC+ROUTE=?` después del arranque.

Una actualización que cambia el formato de las balizas requiere cargar los tres perfiles. Durante la transición, placas con formatos distintos pueden aparecer fuera de alcance.

## Monitor por USB

### Con SPE

~~~powershell
cargo run --manifest-path 'C:\Proyects-cloud\01-proyectos\herramienta-spe\Cargo.toml' -- monitor
~~~

También se puede abrir `.\run.bat` desde la carpeta de SPE. En la interfaz, selecciona el puerto y usa **Espacio** para conectarte. Selecciona **115200 bps**, pasa a la barra TX con **Tab** y envía con **Enter**. Si hay tres paneles abiertos, enfoca el puerto con **←/→** antes de enviar y mantén desactivado el envío a todos los puertos.

Para un solo módulo también puedes usar PlatformIO con terminación de línea CRLF.

~~~powershell
pio device monitor -p COM22 -b 115200 --eol CRLF
~~~

| Comando | Lectura o acción |
| --- | --- |
| `AT` | Comprueba que el nodo responde por serie. Espera `OK`. |
| `AT+VER=?` | Muestra la versión RUI3 que informa el módulo. |
| `ATZ` | Reinicia la aplicación. Después debe volver a aparecer el panel. |
| `ATC+PEERS=?` | Devuelve el ID local y la máscara de vecinos alcanzables. |
| `ATC+ROUTE=?` | Devuelve ID local, máscara directa, máscara seleccionada por puente, máscara recibida por puente e ID del puente seleccionado. |
| `ATC+ISOLATE=N` | En banco, ignora durante 30 segundos las recepciones directas desde el RAK N. Usa un ID distinto al local. |
| `ATC+ISOLATE=0` | Quita el filtro de banco. El estado se actualiza con las próximas balizas. |

Las máscaras son decimales. **RAK 01 = 1**, **RAK 02 = 2**, **RAK 03 = 4**. Se suman los valores de los nodos presentes.

~~~text
ATC+ROUTE=3,2,1,1,2
~~~

El ejemplo sale del RAK 03. Oye directamente al 02, recibe al 01 por puente y selecciona al 02 para ese recorrido. En cambio, `ATC+ROUTE=3,3,0,1,0` indica que 03 oye directamente a 01 y 02. Todavía conserva un registro reciente de una copia retransmitida del 01, pero la ruta elegida es directa.

## Demostración del puente

Con los tres nodos próximos y el mismo firmware, las estrellas remotas deben aparecer verdes al recibir sus primeras balizas. El rótulo `RAK 0X LOCAL` y el doble aro azul identifican el módulo que tienes en la mano.

~~~mermaid
flowchart LR
    A["RAK 01 · origen"] --> B["RAK 02 · puente"]
    B --> C["RAK 03 · destino"]
    A -.- X["Enlace directo no disponible"]
    X -.- C
~~~

Elige la fila del puente que quieres probar. Envía los dos comandos en sus respectivos puertos dentro de la misma ventana de 30 segundos.

| Puente a probar | Primer extremo | Segundo extremo | Ruta esperada de ida |
| --- | --- | --- | --- |
| **RAK 02** | RAK 01 → `ATC+ISOLATE=3` | RAK 03 → `ATC+ISOLATE=1` | 01 → 02 → 03 |
| **RAK 01** | RAK 02 → `ATC+ISOLATE=3` | RAK 03 → `ATC+ISOLATE=2` | 02 → 01 → 03 |
| **RAK 03** | RAK 01 → `ATC+ISOLATE=2` | RAK 02 → `ATC+ISOLATE=1` | 01 → 03 → 02 |

1. Espera a que se intercambien los anuncios de vecinos. En el extremo de destino, el remoto pasa a ámbar y aparece el trazo del puente.
2. Observa el punto durante una baliza nueva. El registro serie muestra, por ejemplo, `CEFALON BALIZA | RAK 03 | 01>02>03`.
3. Envía `ATC+ISOLATE=0` a ambos extremos. Tras recibir balizas directas, deben volver a verde. El filtro también caduca por sí solo.

El filtro solo sirve para repetir la prueba con los módulos en la misma mesa. El reenvío entre placas se transmite por radio. Para una prueba de campo, separa dos extremos hasta perder el enlace directo y coloca el tercero donde oiga a ambos.

## Leer la pantalla

| Elemento | Significado |
| --- | --- |
| Doble aro y rótulo azul | ID del módulo local |
| Estrella verde | El módulo local oye a ese RAK directamente |
| Estrella ámbar | La baliza de ese RAK llega por otro módulo |
| Aro tenue | El módulo local no ha recibido una baliza reciente de ese RAK |
| Punto blanco en movimiento | Recorrido de una baliza recibida, o de un reenvío transmitido por el puente |
| RSSI y SNR | Valores reales de la mejor señal recibida directamente por la radio local |
| Temperatura y humedad | Valores de demostración |
| UG63 | Referencia visual del proyecto Alto Verde |

En el puente, el punto se activa cuando termina la transmisión. En el destino se activa al recibir la baliza. La pantalla del puente registra el envío y la del destino confirma la recepción local. El firmware actual no implementa un acuse de extremo a extremo.

## Radio y balizas

| Parámetro | Valor en el firmware |
| --- | --- |
| Modo | LoRa P2P |
| Frecuencia | 916,8 MHz |
| Factor de dispersión y ancho de banda | SF7 · 125 kHz |
| Tasa de codificación, preámbulo y potencia | 4/5 · 8 símbolos · 5 dBm |
| Intervalo de baliza por módulo | Aproximadamente 4–5 s, con variación entre nodos |
| Vigencia de un enlace sin señal nueva | 16 s |
| Alcance de la ruta implementada | Tres IDs y hasta dos saltos |

Cada módulo anuncia los vecinos que oye directamente. Si un RAK oye directamente al origen y el otro extremo anunció que no oye a ese origen, puede reenviar la baliza al extremo. En el receptor, las rutas directas tienen prioridad. El puente reenvía balizas originales y el destino reconoce el origen, el emisor del último salto y el destino del paquete recibido. Eso determina el camino del punto.

La baliza de presencia tiene ocho bytes. La versión usada por los tres perfiles actuales es `0x03`.

| Byte | Campo | Contenido |
| ---: | --- | --- |
| 0–2 | Marca y versión | `0x43 0x46 0x03` |
| 3 | Origen | ID que originó la baliza |
| 4 | Emisor | ID que la transmitió en este salto |
| 5 | Secuencia | Contador de la baliza original |
| 6 | Destino | `0` en el anuncio directo o ID del extremo en un reenvío |
| 7 | Vecinos directos | Máscara en un anuncio directo. `0` en un reenvío. |

## Estado y próximos pasos

| Componente | Estado documentado |
| --- | --- |
| TFT y montaje | Tres TFT de la misma familia y pinout. En RAK 01 se corrigió el intercambio de SCL y SDA. |
| LoRa P2P | Los tres RAK se oyeron directamente en banco. |
| Puente dinámico | Se verificaron los tres roles de puente en ambos sentidos con el enlace directo filtrado en los extremos. También se comprobó el retorno a enlaces directos. |
| Animación de rutas | Se verificó por serie el evento de animación con el origen, puente y destino que correspondían a la prueba de radio. |
| Prueba física de alcance | Pendiente fuera del banco. |
| BME280 y MPU6050 | Cableado previsto. Queda integrar temperatura, humedad y movimiento reales. |
| UG63 y ChirpStack | Pertenecen a la integración LoRaWAN. El enlace P2P de Cefalón funciona entre los tres RAK. |
| Maqueta web de la represa | [Disponible como demostración local](../lab/README.md). Sus videos, lecturas y controles representan un proceso simulado. |

## Dónde vive cada pieza

| Archivo | Función |
| --- | --- |
| [`platformio.ini`](../platformio.ini) | Perfiles de compilación e ID de cada RAK |
| [`src/cefalon.cpp`](../src/cefalon.cpp) | Radio, rutas, animación y TFT |
| [`include/cefalon_frames.h`](../include/cefalon_frames.h) | Fondo gráfico generado y comprimido |
| [`tools/render_cefalon.py`](../tools/render_cefalon.py) | Regenera el fondo desde el SVG de la vista previa HTML con Pillow y Playwright |
| [`lab/index.html`](../lab/index.html) | Entrada al panel web de Alto Verde |
| [Guía de los perfiles LoRaWAN](../firmware/AltoVerde_RAK3172_RUI3/README.md) | Firmware separado, roles y registro en ChirpStack |

Para compilar el firmware basta con el fondo generado que ya está en el proyecto. Si cambias el arte, `python tools/render_cefalon.py --help` muestra los argumentos para regenerarlo a partir de `Cefalón · Vista previa GC9A01.html`.
