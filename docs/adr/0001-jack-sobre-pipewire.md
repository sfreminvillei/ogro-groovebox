# ADR-0001: JACK sobre PipeWire como backend inicial

- Estado: aceptada para M0/M1
- Fecha: 2026-09-26

## Contexto

La máquina de referencia usa PipeWire 1.0.0, `pipewire-jack`, WirePlumber 0.4.16 y JACK2 1.9.21. El diagnóstico confirmó que `pw-jack jack_lsp` expone correctamente captura, reproducción y MIDI Bridge.

## Decisión

El primer backend implementará la API JACK y el programa se ejecutará mediante `pw-jack`. El cliente usará `JackNoStartServer` para no intentar arrancar un servidor JACK separado.

## Razones

- API pequeña y madura.
- Callback realtime y puertos explícitos.
- Conteo de xruns y consulta de carga disponibles desde la API.
- Integración comprobada con el PipeWire ya activo.
- Mantiene el motor desacoplado del servidor de audio.

## Consecuencias

- Los comandos de M0/M1 deben usar `pw-jack`.
- CMake necesita el módulo `jack` de `pkg-config`.
- Un backend ALSA directo o PipeWire nativo queda fuera del alcance inicial.
- El backend podrá reemplazarse sin reescribir el futuro `AudioEngine`.
