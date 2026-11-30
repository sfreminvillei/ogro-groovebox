# Reporte de construcción M0

## Contenido implementado

- Proyecto CMake C++17.
- CLI con `--hello`, `--version`, `--self-test` y `--probe`.
- Cliente JACK con `JackNoStartServer`.
- Dos puertos de salida estéreo.
- Callback realtime que sólo obtiene buffers, escribe silencio y actualiza contadores atómicos.
- Callbacks de xrun, sample rate, tamaño de buffer y apagado del servidor.
- Conexión automática a puertos físicos fuera del callback.
- Informe por segundo y resumen final.
- Calentamiento separado de la medición estable.
- Medición del tamaño real entregado a cada callback.
- Dos pruebas CTest que no necesitan servidor de audio.
- Plantilla para registrar el benchmark del MacBook.

## Validación realizada antes de entregar

- Sintaxis C++17 comprobada con GCC 13 y todas las advertencias configuradas por el proyecto.
- Sin advertencias ni errores en `main.cpp` y `JackAudioProbe.cpp` usando declaraciones compatibles con la API JACK empleada.
- Rutas, includes y comandos revisados.

## Validación pendiente en la máquina objetivo

El entorno de empaquetado no dispone de CMake ni de los headers JACK reales. Por ello, el enlazado con JACK y la ejecución realtime deben validarse en el MacBook, que ya tiene GCC 12.2, CMake 3.25.1, JACK 1.9.21 y `libjack-jackd2-dev`.

No se considerará aprobado M0 hasta completar las pruebas descritas en `README.md`.

## Revisión 0.0.2-m0

La primera ejecución real mostró siete xruns concentrados en los primeros cuatro segundos y ninguno durante los siguientes 47 segundos. También mostró aproximadamente 93 callbacks por segundo y 48 000 frames procesados por segundo: evidencia de bloques reales de 512 frames aunque `jack_get_buffer_size()` anunció 1024.

La revisión 0.0.2-m0 conserva el valor anunciado, mide directamente `nframes` dentro de `process()`, informa mínimo/máximo/promedio y separa los xruns de calentamiento de los xruns durante la fase estable.

## Aprobación en hardware objetivo

M0 fue aprobado el 26 de septiembre de 2026 en el MacBookPro7,1.

La prueba limpia de 600 segundos procesó 28 801 024 frames en callbacks constantes de 1024 frames, con cero xruns, cero desconexiones, 7 920 KiB de memoria residente máxima y temperaturas finales de 54–55 °C en CPU y 63 °C en GPU.

El backend JACK sobre PipeWire queda validado. El siguiente milestone añadirá carga y reproducción WAV con `libsndfile`, manteniendo intactas las restricciones realtime comprobadas aquí.
