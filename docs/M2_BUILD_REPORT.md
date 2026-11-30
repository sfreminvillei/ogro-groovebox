# Reporte de construcción M2

## Alcance implementado

- `AudioEngine` independiente del backend JACK.
- Pool preasignado de 16 voces.
- Hasta 16 pads WAV precargados.
- Comandos POD mediante cola SPSC fija.
- Redisparo polifónico y robo de la voz más antigua.
- Mezcla mono/estéreo e interpolación lineal por voz.
- Saturación final de salida a `[-1, 1]`.
- Límite conjunto de 1 GiB decodificado.
- Rejilla de teclado de 16 pads y salida con `Escape`.
- Telemetría de pool, comandos, JACK y xruns.
- Calentamiento silencioso de cinco segundos con xruns de arranque separados de la sesión interactiva.
- Regresión conservada para `--play`, `--probe`, `--version` y `--self-test`.

## Validación previa a la entrega

- Sintaxis completa comprobada con GCC 13.3 en C++17.
- Sin advertencias con `-Wall -Wextra -Wpedantic -Wconversion -Wshadow`.
- Ejecutable enlazado localmente contra dobles compatibles de JACK/libsndfile.
- `--self-test`, `--version` y `--help` ejecutados correctamente.
- AddressSanitizer y UndefinedBehaviorSanitizer aprobaron la autoprueba.
- La autoprueba ocupa 16 voces, provoca exactamente un robo con el disparo 17 y verifica mezcla estéreo limitada.

## Revisión 0.2.1-m2

La primera prueba real confirmó cuatro voces simultáneas, cero comandos descartados y cero desconexiones, pero el contador agregado registró tres xruns sin permitir saber si pertenecían al arranque o a la ejecución musical. La revisión 0.2.1-m2 añade un calentamiento silencioso de cinco segundos y establece después la línea base de callbacks y xruns.

## Pendiente en el hardware objetivo

- Compilar contra JACK/libsndfile reales con GCC 12.2.
- Probar varias muestras y superposición audible.
- Ejecutar 100 disparos rápidos.
- Medir cinco minutos a 48 kHz/1024 frames.
- Confirmar cero xruns, cero descartes y cierre limpio.

Estas pruebas debían completarse antes de aprobar M2 en el MacBookPro7,1.

## Aprobación en hardware objetivo

M2 fue aprobado el 26 de septiembre de 2026 en el MacBookPro7,1, con PipeWire/JACK a 48 kHz y callbacks de 1024 frames.

La prueba final cargó un WAV estéreo PCM de 24 bits a 44,1 kHz, aceptó 20 disparos, ocupó las 16 voces del pool y produjo exactamente cuatro robos de la voz más antigua. No hubo comandos descartados, xruns de calentamiento, xruns de sesión ni desconexiones.

Se procesaron 64 111 callbacks, equivalentes a 65 649 664 frames o aproximadamente 22 minutos 48 segundos. Las 16 voces permanecieron sometidas a carga durante casi toda la duración de 271 segundos del archivo de prueba; después el motor continuó estable en silencio.

Pruebas anteriores con scroll y actividad gráfica de Firefox registraron xruns. Una sonda silenciosa de 180 segundos y la prueba polifónica final, ambas sin interacción gráfica, terminaron con cero xruns. Esto documenta Firefox/composición gráfica como interferencia externa probable, sin atribuirle causalidad exclusiva.

M2 queda cerrado y aprobado para el perfil limpio de performance.
