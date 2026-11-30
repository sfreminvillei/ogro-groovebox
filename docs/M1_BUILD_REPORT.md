# Reporte de construcción M1

## Contenido implementado

- Backend JACK reutilizable con procesador de audio desacoplado.
- Carga WAV mediante `libsndfile`, completa antes de activar JACK.
- Validación de contenedor, canales, metadatos y límite de memoria.
- Reproductor mono/estéreo de una voz.
- Interpolación lineal para adaptar el sample rate del archivo al del servidor.
- Control interactivo con `Espacio`, `q` y `Ctrl+C`.
- Terminal restaurada automáticamente al salir.
- Cola SPSC fija entre los hilos principal y realtime.
- Callback sin asignaciones, disco, mutex, espera ni salida de texto.
- Autoprueba offline de cola, duplicación mono e interpolación.
- Sonda JACK de M0 conservada como regresión.

## Validación realizada antes de entregar

- Todos los archivos C++ comprobaron sintaxis C++17 con GCC 13.3 y las opciones `-Wall -Wextra -Wpedantic -Wconversion -Wshadow`.
- La comprobación terminó sin errores ni advertencias.
- El reproductor se compiló y ejecutó en una prueba offline independiente: duplicación mono e interpolación 2→4 Hz correctas.
- Se revisó que el callback sólo accede a memoria precargada y estructuras de capacidad fija.

El entorno de empaquetado no tiene CMake ni los paquetes JACK/libsndfile reales. Por eso el enlazado y la ejecución de audio quedan pendientes en el MacBook, que sí dispone de las dependencias verificadas.

## Criterios para aprobar M1

- CMake encuentra `jack` y `sndfile`, compila sin advertencias nuevas y CTest aprueba.
- Los WAV mono y estéreo se cargan y reproducen correctamente.
- Un WAV a 44,1 kHz conserva tono y duración al reproducirse con servidor a 48 kHz.
- Los disparos repetidos reinician la voz sin bloqueo ni crash.
- La terminal recupera eco y modo canónico al salir.
- No hay desconexión del servidor.
- En el perfil limpio aprobado para M0, la sesión de prueba termina con cero xruns atribuibles a la aplicación.

## Aprobación en hardware objetivo

M1 fue aprobado funcionalmente el 26 de septiembre de 2026 en el MacBookPro7,1 usando el perfil seguro de 48 kHz y 1024 frames.

El archivo de prueba fue un WAV PCM de 24 bits, estéreo, 44,1 kHz y 271,111 segundos. La aplicación lo cargó completamente, lo convirtió a 48 kHz, aceptó cinco disparos y procesó aproximadamente 153 segundos con cero xruns, cero comandos descartados y cero desconexiones. El usuario confirmó que la reproducción se escuchó correctamente en los altavoces integrados.

Una ejecución anterior con callbacks reales de 512 frames produjo 145 xruns. La sonda silenciosa fue estable a 512 después del calentamiento, por lo que M1 conserva 1024 frames como perfil operativo aprobado. La optimización para 512 frames queda fuera del cierre de este milestone.

La escucha adicional con audífonos fue completada por el usuario y confirmó una reproducción clara y satisfactoria. M1 queda cerrado y aprobado.
