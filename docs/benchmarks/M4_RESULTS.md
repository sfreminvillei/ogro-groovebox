# Resultados de validación M4 — APROBADO

Fecha: 26 de septiembre de 2026

## Construcción

- [x] CMake encontró JACK y libsndfile.
- [x] Compilación terminada.
- [x] CTest aprobó.
- Versión probada antes del cambio de identidad: `0.4.0-m4`.
- Versión final con la misma lógica de audio: `ogro 0.4.1-m4`.

## Configuración

- Sample rate: 48 000 Hz.
- Buffer: 1024 frames.
- Tempo final: 130 BPM.
- Patrón expuesto por M4: 16 pasos.
- Controlador: Arturia MiniLab mkII.
- Pads cargados: 1.

## Resumen M4 obtenido en el hardware objetivo

```text
Resumen M4
Pads cargados: 1
Tempo final: 130 BPM
Pasos avanzados: 340
Disparos del secuenciador: 22
MiniLab conectado automáticamente: sí
Note On MIDI aceptados: 1
Disparos manuales aceptados: 1
Disparos manuales descartados: 0
Comandos descartados: 0
Robos de voz: 7
Pico de voces simultáneas: 16
Callbacks durante sesión: 3454
Xruns durante calentamiento: 0
Xruns durante sesión: 0
Servidor desconectado inesperadamente: no
```

## Interpretación

- Hubo 23 disparos totales: 22 del secuenciador y uno del MiniLab.
- El pico alcanzó las 16 voces disponibles; los siete disparos restantes explican exactamente los siete robos de voz.
- El secuenciador y MIDI funcionaron simultáneamente.
- Los 3454 callbacks de 1024 frames equivalen a aproximadamente 73,69 segundos a 48 kHz.
- No hubo xruns, descartes ni desconexión del servidor.

## Resultado

- [x] APROBADO con perfil limpio de 48 kHz / 1024 frames.
- [ ] REQUIERE AJUSTES.

M4 queda cerrado. El cambio posterior de nombre a OGRO no modifica la ruta de audio validada.
