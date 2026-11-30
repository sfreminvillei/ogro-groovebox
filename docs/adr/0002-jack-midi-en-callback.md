# ADR 0002 — JACK MIDI en el callback de audio

- Estado: aceptado para M3
- Fecha: 2026-09-26

## Contexto

El Arturia MiniLab mkII aparece simultáneamente como ALSA MIDI y como puerto MIDI del puente PipeWire/JACK. El sampler ya depende de JACK para audio y necesita conservar un callback pequeño, predecible y sin bloqueos.

La cola de comandos M2 es SPSC: el teclado de computadora es su productor y el callback de audio es su consumidor. Introducir MIDI desde el callback como un segundo productor invalidaría esa garantía.

## Decisión

Usar JACK MIDI en el mismo cliente y procesar los eventos dentro del callback:

- registrar un puerto `midi_in`;
- leer el buffer con `jack_midi_get_event_count` y `jack_midi_event_get`;
- dividir el bloque de audio en segmentos usando el offset de cada evento;
- entregar cada Note On válido directamente al motor desde el hilo de audio;
- conservar la cola SPSC exclusivamente para el teclado de computadora;
- conectar automáticamente el puerto cuyo nombre contenga `Arturia MiniLab`.

## Consecuencias

- Los disparos MIDI respetan su posición dentro del bloque.
- No se añade RtMidi ni otro hilo MIDI.
- No hay asignación dinámica, locks ni E/S dentro del callback.
- El mapeo inicial es específico: canal 10 y notas 36–51.
- Un backend ALSA Sequencer sólo se considerará si el puente JACK/PipeWire falla en el hardware objetivo.
