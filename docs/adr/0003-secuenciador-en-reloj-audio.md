# ADR 0003 — Secuenciador dentro del reloj de audio

- Estado: aceptado para M4
- Fecha: 2026-09-26

## Contexto

Un secuenciador basado en `sleep`, timers de la terminal o un hilo independiente acumularía jitter y exigiría convertir tiempo externo a offsets de audio. JACK ya entrega el reloj estable que utiliza el motor.

## Decisión

- Avanzar el transporte desde `AudioEngine::process()`.
- Representar cada paso como una máscara fija de 16 pads.
- Calcular la duración de una semicorchea como `sampleRate * 60 / (BPM * 4)`.
- Conservar el residuo fraccionario en `double` para evitar deriva sistemática.
- Aplicar comandos de edición desde la cola SPSC al inicio de cada segmento procesado.
- Mantener MIDI directo en el callback y la interfaz como único productor de la cola.

## Consecuencias

- Los pasos tienen precisión de frames y comparten reloj con el audio.
- La división de bloques causada por eventos MIDI no reinicia ni desplaza el transporte.
- No se añade ningún hilo ni dependencia.
- Swing, microtiming y sincronización MIDI externa quedan para etapas posteriores.
