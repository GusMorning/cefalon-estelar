# Centro de operaciones Alto Verde

Dashboard local para un laboratorio demostrativo de telemetría LoRaWAN. El mapa es un esquema vectorial: representa embalse, presa, descarga, cinco nodos RAK y gateway UG63; las líneas muestran los enlaces de red. El video va en un panel separado y no determina las ubicaciones.

## Abrir

Abre `index.html` en un navegador. No requiere dependencias ni conexión a ChirpStack. Los clips están en `assets/scenes/`.

## Interacción

- Selecciona un nodo en el mapa para consultar lectura y señal.
- El entorno inicia y permanece en **modo vulnerable**.
- **Repetir lectura antigua** y **Nodo autorizado comprometido** representan eventos aceptados por el escenario.
- **Forzar falla total** reproduce el clip crítico y cambia los valores del gemelo digital.
- El control de compuerta y el sonido son locales; ↻ reinicia el escenario.

Las pruebas son sintéticas y no transmiten RF ni controlan hardware. El modo vulnerable es intencional para visualizar los efectos en el laboratorio; no modifica la seguridad LoRaWAN de los equipos reales.
