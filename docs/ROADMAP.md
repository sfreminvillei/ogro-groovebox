# Ruta de producto — OGRO — GrooveBox

La meta del 100% es una aplicación funcional, instalable y lista para uso personal estable en el MacBookPro7,1. El porcentaje no mide solamente líneas de código: pondera riesgo de tiempo real, interacción, persistencia y entrega.

| Etapa | Alcance | Peso | Criterio de cierre |
|---|---|---:|---|
| M0 | JACK/PipeWire, callback, telemetría | 5% | Sonda estable |
| M1 | Carga y reproducción WAV | 10% | Audio correcto y seguro RT |
| M2 | Pads, mezcla, 16 voces | 15% | Polifonía estable |
| M3 | MiniLab, JACK MIDI, velocidad | 10% | Control físico estable |
| M4 | Secuenciador y transporte | 20% | Patrón preciso y estable |
| M5 | GUI mínima SDL2 | 12% | 16 pads y transporte visual usable |
| M6 | Waveform y puntos start/end | 8% | Edición visual eficiente del sample |
| M7 | Patterns y performance / adaptación Duende | 10% | Grabación, swing, velocity y cambios sincronizados |
| M8 | Mixer, proyectos, exportación y entrega | 10% | Sesión recuperable, render e instalación reproducible |

## Estado

- M0: aprobado.
- M1: aprobado.
- M2: aprobado.
- M3: aprobado.
- M4: aprobado.
- M5: integrado en M6 alpha; pendiente de cerrar la prueba de transporte corregido.
- M6: alpha implementada con carga WAV, waveform, START/END y cuatro modos.
- M7–M8: pendientes.

M5 y M6 suman provisionalmente 12 puntos combinados de sus 20 puntos. Falta compilar y validar M6 alpha en el MacBookPro7,1, especialmente Stop, recorte, selector de archivos y estabilidad JACK.

**Progreso actual de producto: 72%.**
