# Adaptación de MIDI Sequence / Duende Aerodinámico

## Objetivo

OGRO podrá alojar una adaptación nativa del secuenciador MIDI desarrollado para **Duende Aerodinámico — Chiptune & Sequencer**. La intención es conservar sus ideas musicales y de flujo de trabajo sin incrustar un navegador, Electron ni otro runtime web en el proceso de audio.

El código y el formato de proyecto originales de Duende Aerodinámico no están incluidos en este repositorio. Por eso este documento define primero una frontera compatible y una ruta de migración; la compatibilidad exacta de importación se implementará cuando estén disponibles los archivos originales o una muestra de su JSON.

## Base ya disponible en M4

- Reloj de secuenciador dentro del callback de audio.
- Disparos sample-accurate.
- Transporte y tempo independientes de JACK y de la interfaz.
- Comandos POD enviados por una cola SPSC.
- Memoria fija sin asignaciones en tiempo real.
- Longitud activa interna de 16, 32 o 64 pasos; M4 expone únicamente 16.
- MIDI del MiniLab funcionando en paralelo con el patrón.

## Modelo nativo previsto

| Concepto de Duende | Representación prevista en OGRO |
|---|---|
| Secuencia | Proyecto con uno o más patrones |
| Patrón | 16, 32 o 64 pasos y hasta 16 pistas/pads |
| Nota/pad | Evento con pad, velocidad, duración y desplazamiento opcional |
| Tempo | BPM global; automatización se evaluará después |
| Swing | Desplazamiento alterno de pasos sin bloquear el callback |
| Frase/escena | Cadena de patrones con cambio sincronizado |
| Play/Stop | Transporte nativo de OGRO |
| JSON original | Importación validada fuera del hilo de audio |

## Plan por hitos

### M5 — interfaz mínima (implementada)

- Muestra transporte, BPM, pad seleccionado y los 16 pasos actuales.
- Separa modelo, motor y vista para que 32/64 pasos no dependan del tamaño de la pantalla.

### M6 — edición del sample

- Waveform y puntos de inicio/fin por pad.
- Mantener el patrón independiente de los datos pesados del sample.

### M7 — adaptación musical principal

- Longitudes visibles de 16, 32 y 64 pasos.
- Varios patrones y cambios sincronizados al final del compás.
- Grabación MIDI en tiempo real con cuantización configurable.
- Velocidad por paso, swing y microdesplazamiento controlado.
- Mute/solo, duplicar, copiar y pegar.
- Encadenamiento de patrones y escenas inspirado en Duende Aerodinámico.

### M8 — persistencia e intercambio

- Guardar y cargar proyectos OGRO.
- Importador `DuendeSequenceImporter` cuando se conozca el formato original.
- Validación de versión, rangos, referencias y datos incompletos.
- MIDI Learn persistente y exportación/render donde corresponda.

## Frontera de importación

El importador trabajará fuera del callback:

1. Lee el archivo original.
2. Valida versión, tempo, longitud y eventos.
3. Convierte a un modelo intermedio sin dependencias de la interfaz web.
4. Construye un proyecto OGRO completo.
5. Publica al motor solamente estructuras fijas y validadas.

Nunca se analizará JSON, se accederá al disco ni se asignará memoria desde el callback de audio.

## Criterios de aceptación futuros

- Una secuencia importada mantiene tempo, orden, notas/pads y velocidad dentro de tolerancias documentadas.
- Las longitudes 16/32/64 pasan autopruebas de límites y retorno al inicio.
- Los cambios de patrón ocurren en una frontera musical determinista.
- Grabar o editar mientras suena no introduce xruns en el hardware objetivo.
- Un proyecto guardado vuelve a abrirse con el mismo resultado audible.

## Información necesaria para compatibilidad exacta

Cuando se retome el port, conviene aportar el repositorio o exportación original de Duende Aerodinámico y al menos un proyecto/JSON pequeño conocido. Con eso se podrá decidir qué se importa literalmente y qué se adapta al modelo nativo de OGRO.
