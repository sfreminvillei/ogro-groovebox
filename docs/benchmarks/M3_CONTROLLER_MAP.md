# Mapa MIDI — Arturia MiniLab mkII

Captura realizada el 26 de septiembre de 2026 mediante `aseqdump -p 20:0`.

## Teclas y pads

| Control | Canal mostrado por `aseqdump` | Canal MIDI humano | Nota / mensaje |
|---|---:|---:|---:|
| Tecla física más grave, octava inicial | 0 | 1 | 48 |
| Segunda tecla blanca | 0 | 1 | 50 |
| Tecla física más aguda, octava inicial | 0 | 1 | 72 |
| Pad 1 | 9 | 10 | 36 |
| Pad 2 | 9 | 10 | 37 |
| Pad 3 | 9 | 10 | 38 |
| Pad 4 | 9 | 10 | 39 |
| Pad 5 | 9 | 10 | 40 |
| Pad 6 | 9 | 10 | 41 |
| Pad 7 | 9 | 10 | 42 |
| Pad 8 | 9 | 10 | 43 |

## Controles adicionales observados

- Pitch strip: `Pitch Bend`, canal 1.
- Modulation strip: `Control Change 1`, canal 1.
- Knobs observados: CC 112, 74, 71, 76, 77, 93, 73, 75, 114, 18 y 91 según el orden recorrido durante la captura.

M3 utiliza únicamente Note On del canal 10. Las teclas musicales y los controles quedan deliberadamente ignorados.
