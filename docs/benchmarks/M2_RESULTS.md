# Resultados de validación M2

Fecha: 2026-09-26

## Construcción

- [x] CMake encontró JACK y libsndfile.
- [x] Compilación terminada.
- [x] Autopruebas M2 aprobadas.
- Versión: `0.2.1-m2`

## Configuración

- Sample rate JACK: 48 000 Hz
- Buffer real: 1024 frames
- Pads cargados: 1
- Memoria decodificada: aproximadamente 91,22 MiB
- Archivo: `Loufai.wav`, WAV PCM 24-bit estéreo, 44 100 Hz, 271,111 s

## Pruebas funcionales

- [x] El pad cargado responde a su tecla.
- [x] Varias voces se superponen correctamente.
- [x] El redisparo no corta voces anteriores.
- [x] Veinte disparos rápidos no provocan crash ni descartes.
- [x] El robo de voz funciona al superar 16 voces.
- [x] `Escape` restaura la terminal.

## Resumen M2

- Disparos aceptados: 20
- Disparos descartados: 0
- Robos de voz: 4
- Pico de voces simultáneas: 16
- Callbacks durante sesión: 64 111
- Frames procesados estimados: 65 649 664
- Duración estimada: 1 367,70 s (22 min 47,70 s)
- Xruns durante calentamiento: 0
- Xruns durante sesión: 0
- Desconexión inesperada: no

## Resultado

- [x] APROBADO con perfil limpio de 48 kHz / 1024 frames
- [ ] REQUIERE AJUSTES

Observaciones:

- Prueba preliminar con 0.2.0-m2: un pad, cuatro disparos aceptados, cero descartes, cero robos, pico de cuatro voces, 4 699 callbacks y cero desconexiones.
- Esa prueba informó tres xruns agregados; no distinguía arranque de sesión. La revisión 0.2.1-m2 separa ambos periodos para la medición concluyente.
- Una prueba de una voz con actividad gráfica concurrente registró 21 xruns; una de tres voces registró 16.
- La sonda silenciosa de control procesó 180 segundos a 1024 frames con cero xruns.
- Una prueba limpia de cuatro voces procesó aproximadamente 138 segundos con cero xruns.
- La prueba final de 16 voces se ejecutó con cargador, modo presentación y sin interacción con Firefox; terminó con cero xruns.
