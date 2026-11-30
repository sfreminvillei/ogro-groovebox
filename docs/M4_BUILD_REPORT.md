# Reporte de construcción OGRO M4

## Alcance implementado

- `StepSequencer` independiente de JACK y de la interfaz.
- 16 pasos y hasta 16 pads mediante máscaras fijas de 16 bits.
- Tempo 40–240 BPM y resolución de semicorcheas.
- Acumulador de frames en `double` para conservar precisión con tempos fraccionarios respecto al sample rate.
- Play/pausa, reinicio, alternancia de pasos y limpieza por pad mediante comandos POD.
- Edición desde la terminal sin tocar directamente el estado usado por el callback.
- Disparos del secuenciador aplicados antes de mezclar el frame correspondiente.
- Funcionamiento simultáneo con JACK MIDI sample-accurate de M3.
- Telemetría de pasos, disparos, comandos, voces y xruns.
- Nombre público y ejecutable actualizados a `OGRO — GrooveBox` / `ogro`.
- Reserva fija preparada para patrones futuros de 16, 32 o 64 pasos; M4 expone solamente 16.

## Seguridad de tiempo real

El patrón usa un `std::array` fijo y no reserva memoria. Los cambios de interfaz atraviesan la cola SPSC existente, cuyo único productor continúa siendo el hilo principal. MIDI sigue entrando directamente desde el callback y no convierte la cola en multiproductor.

El secuenciador avanza dentro de `AudioEngine::process()`. No usa `sleep`, timers, MIDI clock externo, impresión, locks ni llamadas al sistema.

## Validación previa a la entrega

- Compilación C++17 completa sin advertencias con `-Wall -Wextra -Wpedantic -Wconversion -Wshadow`.
- `--self-test`, `--version` y `--help` ejecutados correctamente.
- AddressSanitizer y UndefinedBehaviorSanitizer aprobaron la autoprueba con detección de fugas desactivada por limitación del supervisor.
- La autoprueba M4 verifica:
  - dos pasos programados;
  - disparos exactamente en los frames 0 y 4 bajo un reloj reducido;
  - avance correcto del transporte;
  - tempo aplicado;
  - pausa sin nuevos pasos ni disparos.
- Se conservan las autopruebas de cola SPSC, interpolación, 16 voces, robo de voz, parser MIDI y velocidad.

## Aprobación en el hardware objetivo

M4 fue aprobado el 26 de septiembre de 2026 en el MacBookPro7,1 con PipeWire/JACK a 48 kHz y callbacks de 1024 frames.

La prueba terminó a 130 BPM tras comprobar el cambio de tempo. El secuenciador avanzó 340 pasos y realizó 22 disparos automáticos. El MiniLab permaneció conectado y añadió un disparo manual en paralelo.

Los 23 disparos totales ocuparon las 16 voces y produjeron exactamente siete robos. Se procesaron 3 454 callbacks, equivalentes a aproximadamente 73,69 segundos. No hubo xruns de calentamiento o sesión, comandos o disparos descartados, ni desconexiones.

M4 queda cerrado y aprobado. La evolución inspirada en MIDI Sequence / Duende Aerodinámico se reserva para M7 sobre este mismo núcleo nativo.
