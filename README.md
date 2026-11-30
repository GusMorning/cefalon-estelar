# Cefalón · Red estelar de tres RAK

Tres módulos RAK3172‑Base intercambian balizas LoRa P2P y muestran su red en pantallas circulares GC9A01. Cada pantalla identifica su módulo, dibuja los vecinos alcanzables y anima el recorrido de las balizas que recibe. Si un enlace directo se pierde, el tercer RAK puede servir de puente.

![Ilustración de Cefalón con enlace directo y con relevo](docs/img/cefalon-mapa.png)

*Ilustración de la interfaz con valores de ejemplo. Los tres módulos muestran el mismo diseño con su propio ID.*

| Guía | Qué encontrarás |
| --- | --- |
| [Montaje y cableado](docs/cefalon.md#montaje) | Pines de la TFT, alimentación y diagnóstico de pantalla negra |
| [Compilar y cargar](docs/cefalon.md#compilar-y-cargar) | Dependencias compartidas, perfiles y bootloader RAK |
| [Monitor por USB](docs/cefalon.md#monitor-por-usb) | SPE, comandos AT y lectura de la máscara de vecinos |
| [Demostrar el puente](docs/cefalon.md#demostración-del-puente) | Cómo probar cada uno de los tres roles y restaurar el enlace directo |
| [Cómo funciona la radio](docs/cefalon.md#radio-y-balizas) | Parámetros, formato de baliza y elección del camino |
| [Estado y próximos pasos](docs/cefalon.md#estado-y-próximos-pasos) | Qué está verificado y qué queda por integrar |

## Abrir el proyecto

~~~powershell
Set-Location 'C:\Proyects-cloud\Workspace\AIO\01-Proyectos\IoT-LoRa\RAK3172\TEMA_CIBERMESH'
pio device list
pio run -e tft_cefalon_01 -e tft_cefalon_02 -e tft_cefalon
~~~

| Nodo en pantalla | Perfil PlatformIO | Puerto de referencia |
| --- | --- | --- |
| RAK 01 | `tft_cefalon_01` | COM21 |
| RAK 02 | `tft_cefalon_02` | COM13 |
| RAK 03 | `tft_cefalon` | COM22 |

Los COM pueden cambiar al mover los USB. Comprueba la asignación antes de cargar y conserva un ID distinto en cada placa.

## Los otros dos componentes de Alto Verde

| Componente | Función |
| --- | --- |
| [Panel web de la represa](lab/README.md) | Gemelo digital con topología, videos y escenarios de demostración. Se abre por separado. |
| [Firmware LoRaWAN](firmware/AltoVerde_RAK3172_RUI3/README.md) | Perfiles separados para UG63 y ChirpStack, con telemetría sintética. Cefalón usa P2P y no necesita el gateway para funcionar. |
