# Resultados de validación M1

Fecha: 2026-09-26

## Construcción

- [x] CMake encontró JACK.
- [x] CMake encontró libsndfile.
- [x] Compilación terminada.
- [x] Autoprueba offline del paquete aprobada.
- Versión informada: `0.1.0-m1`

## Archivo probado

- Ruta/nombre: `/home/sfreminvillei/Descargas/Loufai.wav`
- Contenedor y subtipo: WAV / PCM 24-bit
- Canales: 2
- Sample rate original: 44 100 Hz
- Frames/duración: 11 956 000 / 271,111 s
- Sample rate de salida JACK: 48 000 Hz
- Buffer JACK aprobado: 1024 frames

## Pruebas funcionales

- [x] Hay silencio antes del primer disparo.
- [x] `Espacio` reproduce desde el comienzo.
- [x] `Espacio` durante la reproducción reinicia la muestra.
- [x] El archivo estéreo se conectó a FL/FR y se escuchó correctamente.
- [x] `q` restaura la terminal y termina limpiamente.
- [x] Sin cortes o alteraciones audibles reportadas en los altavoces integrados.
- [x] Escucha adicional con audífonos: sonido claro y satisfactorio.

## Resumen de ejecución

- Disparos aceptados: 5
- Disparos descartados: 0
- Callbacks: 7 174
- Frames estimados: 7 346 176
- Tiempo procesado estimado: 153,05 s
- Xruns: 0
- Desconexión inesperada: no

## Resultado

- [x] APROBADO con perfil seguro de 48 kHz / 1024 frames
- [ ] REQUIERE AJUSTES

Observaciones:

- La primera reproducción con callbacks de 512 frames registró 145 xruns.
- La sonda silenciosa a 512 frames registró 13 xruns durante calentamiento y cero durante los 60 segundos medidos.
- Tras forzar 1024 frames, la reproducción terminó con cero xruns.
- El quantum de 512 queda pendiente de optimización; no bloquea M1 porque el perfil de 1024 cumplió estabilidad y calidad funcional.
- La prueba final con audífonos confirmó buena calidad audible. M1 queda cerrado.
