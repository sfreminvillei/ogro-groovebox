# Resultados de benchmark M0

Fecha: 2026-09-26

## Sistema

- Kernel: Linux 6.1.0-53-amd64, Debian/MX 12
- Compilador: GCC/G++ 12.2.0
- Versión del paquete: 0.0.2-m0

## Configuración JACK/PipeWire

- Sample rate: 48 000 Hz
- Quantum/buffer limpio: 1024 frames
- Frames reales por callback, promedio: 1024.00
- Frames reales por callback, rango: 1024–1024
- Duración calculada por bloque: 21.33 ms
- Puertos físicos detectados: estéreo analógico FL/FR
- Latencia JACK reportada: 0–0 frames; dato no útil bajo esta compatibilidad

## Prueba corta — 60 segundos

- Callbacks: 5 625
- Frames: 2 880 000
- Xruns durante calentamiento: 0
- Xruns durante medición: 0
- Carga JACK: aproximadamente 1–3 % en las pruebas observadas
- ¿Hubo desconexión del servidor?: no

## Prueba sostenida — 600 segundos

- Callbacks: 28 126
- Frames: 28 801 024
- Xruns durante calentamiento: 0
- Xruns durante medición: 0
- Carga JACK final: estable; sin deadline misses
- Tiempo de CPU de usuario: 0.97 s
- Tiempo de CPU de sistema: 1.10 s
- CPU reportada por `time`: 0 % por redondeo; aproximadamente 0.34 % de un núcleo
- RAM máxima residente: 7 920 KiB
- Tiempo total: 10:05.11
- Swaps: 0
- Major page faults: 0
- Código de salida: 0

## Temperaturas

- CPU antes: registrada localmente; no incluida en el resumen comunicado
- CPU después: 55 °C / 54 °C
- GPU antes: registrada localmente; no incluida en el resumen comunicado
- GPU después: 63 °C
- Ventilador antes: registrado localmente
- Ventilador después: 1 999 RPM

## Resultado

- [x] CMake configuró correctamente.
- [x] Compilación limpia.
- [x] CTest aprobó.
- [x] Puertos visibles.
- [x] Cero xruns atribuibles a la app en perfil limpio.
- [x] Sin aumento continuo de RAM.
- [x] Sin desconexión del servidor.
- [x] Temperatura aceptable.

Decisión: `APROBADO`

Observaciones:

- Con Firefox activo en el grafo se observó quantum efectivo de 512 frames y una ráfaga de 14 xruns durante una prueba de 600 segundos.
- En perfil limpio —sin Firefox, con cargador, modo presentación y salvapantallas inhibido— el grafo trabajó a 1024 frames y completó 600 segundos sin xruns.
- Se modificaron varias condiciones a la vez; todavía no se atribuye causalidad exclusiva a Firefox.
- M0 demuestra estabilidad del backend y callback. La reducción controlada de latencia se tratará progresivamente en milestones posteriores.
