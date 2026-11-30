# Resultados de validación M3

Fecha: 2026-09-26

## Construcción

- [x] CMake encontró JACK y libsndfile.
- [x] Compilación terminada con GCC 12.2.
- [x] CTest aprobó.
- Versión: `0.3.0-m3`

## Configuración

- Sample rate JACK: 48 000 Hz
- Buffer real: 1024 frames
- Controlador: Arturia MiniLab mkII
- Autoconexión PipeWire/JACK MIDI: confirmada
- Pads cargados en la prueba final: 8
- Archivo repetido: `Loufai.wav`, WAV PCM 24-bit estéreo, 44 100 Hz, 271,111 s

## Pruebas funcionales

- [x] Autoconexión MIDI confirmada.
- [x] Pad 1 dispara sample 1.
- [x] Pads 2–8 corresponden a samples 2–8.
- [x] Golpe suave/fuerte cambia el nivel de forma audible.
- [x] Teclas musicales no disparan pads.
- [x] Knobs, pitch y mod no disparan pads.
- [x] Veinte golpes rápidos no provocan crash ni descartes.
- [x] Robo de voz funciona al superar 16 voces.
- [x] `Escape` restaura la terminal.

## Prueba funcional de ocho pads

- Eventos MIDI recibidos: 76
- Note On aceptados: 38
- Eventos ignorados: 38 Note Off
- Eventos malformados: 0
- Disparos aceptados: 38
- Disparos descartados: 0
- Robos de voz: 22
- Pico de voces: 16
- Callbacks: 2 415
- Xruns durante calentamiento: 2
- Xruns durante sesión: 11
- Desconexión inesperada: no

Esta ejecución aprobó funcionalidad pero no rendimiento. Se repitió bajo el perfil limpio establecido en M2.

## Prueba limpia concluyente

- Eventos MIDI recibidos: 40
- Note On aceptados: 20
- Eventos ignorados: 20 Note Off
- Eventos malformados: 0
- Disparos aceptados: 20
- Disparos descartados: 0
- Robos de voz: 4
- Pico de voces simultáneas: 16
- Callbacks durante sesión: 7 363
- Frames procesados estimados: 7 539 712
- Duración estimada: 157,08 s (2 min 37,08 s)
- Xruns durante calentamiento: 0
- Xruns durante sesión: 0
- Desconexión inesperada: no

La relación es exacta: 20 disparos menos las 16 voces disponibles produjo cuatro robos. Los 40 eventos corresponden a 20 Note On aceptados y sus 20 Note Off deliberadamente ignorados.

## Resultado

- [x] APROBADO con perfil limpio de 48 kHz / 1024 frames
- [ ] REQUIERE AJUSTES

Observaciones:

- La respuesta a velocidad se confirmó auditivamente: un golpe fuerte sonó más alto que uno suave.
- La estabilidad sostenida del motor compartido está respaldada adicionalmente por la prueba M2 de aproximadamente 22 minutos 48 segundos con cero xruns.
- La interacción gráfica intensa con Firefox permanece documentada como posible contaminante externo; durante performance se recomienda cargador, modo presentación y evitar interacción gráfica concurrente.
