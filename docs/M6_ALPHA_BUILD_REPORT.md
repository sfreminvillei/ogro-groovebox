# Informe de construcción — OGRO M6 alpha

## Alcance

- Carga WAV en el pad seleccionado mediante `zenity` o `yad`.
- Forma de onda precalculada durante la carga, nunca en el callback JACK.
- Región START/END por pad.
- Modos ONE SHOT, TOGGLE, GATE y LOOP.
- PAUSA deja sonar las voces existentes.
- STOP detiene y rebobina el secuenciador y silencia solamente sus voces.
- PANIC detiene transporte y silencia todas las voces.
- Feedback de pad activo, Note On MIDI y velocity.
- Recarga segura: JACK se cierra antes de reemplazar los datos del pad y se reconecta después.

## Seguridad de tiempo real

El callback no abre archivos, no dibuja, no ejecuta SDL y no asigna memoria. Los cambios de región, modo y transporte llegan por la cola SPSC. La carga y el cálculo de la forma de onda ocurren en el hilo de interfaz.

## Verificación disponible en el entorno de construcción

- Compilación sintáctica C++17 con `-Wall -Wextra -Wpedantic -Wconversion -Wshadow`: correcta para todos los archivos modificados.
- Arnés ejecutable del motor: Toggle, START/END, Loop, Panic y Stop del secuenciador: correcto.
- La construcción CMake completa no se ejecutó en el contenedor porque no contiene CMake ni los paquetes de desarrollo JACK/SDL2/libsndfile.

La aprobación requiere compilar y ejecutar CTest en el equipo objetivo, seguido de la prueba descrita en `docs/benchmarks/M6_ALPHA_RESULTS.md`.
