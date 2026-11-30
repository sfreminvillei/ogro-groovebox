# Reporte de construcción M3

## Alcance implementado

- Entrada JACK MIDI integrada en el cliente `groovebox-m3`.
- Puerto `midi_in` registrado únicamente para el modo pads.
- Autoconexión por coincidencia con `Arturia MiniLab`.
- Parser MIDI pequeño, determinista y sin asignaciones en tiempo real.
- Mapeo canal 10, notas 36–51; notas 36–43 verificadas en el MiniLab mkII.
- Note On con velocidad 1–127 dispara el pad correspondiente.
- Ganancia lineal por voz basada en velocidad.
- Eventos aplicados en su offset JACK exacto mediante procesamiento segmentado del bloque.
- MIDI directo al motor desde el hilo de audio, sin convertir la cola SPSC en multiproductor.
- MIDI deshabilitado durante los cinco segundos de calentamiento.
- Telemetría MIDI añadida al resumen de sesión.
- Regresión conservada para teclado M2, `--play`, `--probe`, `--version` y `--self-test`.

## Seguridad de tiempo real

El callback JACK obtiene los eventos desde el buffer MIDI preasignado por JACK. No realiza E/S de disco, impresión, asignación dinámica, locks ni espera. Cada Note On válido inicia una voz directamente en el mismo hilo que mantiene el pool.

El teclado de computadora sigue siendo el único productor de la cola SPSC. Esto evita usar una cola de un solo productor desde dos hilos diferentes.

## Validación previa a la entrega

- Sintaxis y enlace completos comprobados en C++17 mediante dobles compatibles de JACK/libsndfile.
- Sin advertencias con `-Wall -Wextra -Wpedantic -Wconversion -Wshadow`.
- `--self-test`, `--version` y `--help` ejecutados correctamente.
- AddressSanitizer y UndefinedBehaviorSanitizer aprobaron la autoprueba; LeakSanitizer no está disponible bajo el supervisor del entorno de construcción.
- La autoprueba verifica:
  - cola SPSC;
  - interpolación heredada;
  - 16 voces y robo de la voz 17;
  - canal y nota del pad 1;
  - rechazo de una tecla del canal musical;
  - detección de mensaje truncado;
  - escala de velocidad `64/127`.

## Aprobación en el hardware objetivo

M3 fue aprobado el 26 de septiembre de 2026 en el MacBookPro7,1 con GCC 12.2, PipeWire/JACK a 48 kHz y callbacks de 1024 frames.

La autoconexión encontró correctamente el puerto PipeWire MIDI Bridge del Arturia MiniLab mkII. Los ocho pads físicos respondieron en orden, las teclas y controles quedaron filtrados y la diferencia de volumen entre golpes suaves y fuertes fue confirmada auditivamente.

La prueba funcional de ocho pads recibió 38 pares Note On/Note Off, alcanzó 16 voces y produjo exactamente 22 robos de voz, sin descartes ni eventos malformados. Una primera ejecución registró 11 xruns de sesión, por lo que no se usó para aprobar rendimiento.

La repetición limpia concluyente recibió exactamente 20 Note On y 20 Note Off, produjo 20 disparos, ocupó las 16 voces y realizó cuatro robos. Procesó 7 363 callbacks, equivalentes a 7 539 712 frames o aproximadamente 157,08 segundos. Terminó con cero xruns de calentamiento, cero xruns de sesión, cero descartes, cero eventos malformados y cero desconexiones.

La estabilidad continua del motor de audio ya estaba respaldada por la prueba M2 de aproximadamente 22 minutos 48 segundos. M3 queda cerrado y aprobado para el perfil limpio de performance.
