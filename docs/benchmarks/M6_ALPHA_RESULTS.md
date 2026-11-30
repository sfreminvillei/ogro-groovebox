# Resultados M6 alpha — sampler visual

Fecha: 2026-10-11
Equipo objetivo: MacBookPro7,1 / Core 2 Duo P8800
Equipo de estas pruebas: Intel Core i7-7500U, Linux, 15 GiB RAM
PipeWire: 48000 Hz / quantum 1024
Versión esperada: `ogro 0.6.0-m6-alpha`

## Compilación

- CMake 4.2.3: CORRECTO
- GCC 15.2.0 / Release: CORRECTO
- Build: CORRECTO
- CTest: CORRECTO, 3/3 pruebas aprobadas

## Validación automática

- `ogro --version`: `ogro 0.6.0-m6-alpha`
- `ogro --self-test`: `SELF-TEST OK`
- `ogro --ui-self-test` con SDL virtual: CORRECTO
- Sonda JACK/PipeWire de 1 s: CORRECTO
- Sample rate: 48000 Hz
- Buffer JACK: 1024 frames / 21.33 ms
- Carga JACK observada: 0.28%
- Xruns durante calentamiento: 0
- Xruns durante medición: 0
- Arranque y cierre automatizado de GUI M6: CORRECTO
- Frames visuales en la prueba: 85
- Comandos descartados: 0
- Servidor desconectado inesperadamente: no

## Revisión de interfaz y teclado — 2026-10-11

- Equipo de esta ejecución: Intel Core i7-7500U, Linux, 15 GiB RAM. El MacBookPro7,1 sigue siendo el equipo objetivo; estos resultados no sustituyen su prueba.
- La foto del usuario mostró superposición entre la última fila de pads y la waveform. Se cambió la geometría para separar ambas áreas.
- CTest después del cambio: 3/3 aprobadas. Incluye pruebas de hitboxes, teclas, liberación Gate, pérdida de foco, zoom/marcadores y modos Gate/Loop.
- GUI con WAV sintético estéreo de 2 segundos / 48 kHz: abrió y cerró normalmente; 0 xruns durante 4 segundos, 0 comandos descartados.
- Carga desde el selector gráfico real y rendimiento con los WAV del usuario: pendiente de revalidar visual y auditivamente.

## Revisión de pasos, edición y layout — 2026-10-11

- CTest después del cambio: 3/3. Las pruebas incluyen clic en onda sin I/K (sin efecto), edición START/END con I/K, snapshots de pads por paso, recorte en memoria y hitboxes de copiar/pegar/crop.
- El editor ahora selecciona un paso y muestra sus pads activados; Tab transforma los pads en toggles de ese paso. Shift+tecla de pad permite colocar el pad seleccionado en un paso directo.
- Copiar/pegar (`F2/F3`) y crop (`F4`) corren fuera del hilo de audio y se limitan a la memoria; no modifican WAV originales.
- Captura visual de la ventana 960 × 760 con WAV sintético de 2 s: sin solapes entre pads, pasos, onda y barra de estado. Logo y subtítulo alineados en anchura.
- Prueba real de arranque/cierre con PipeWire/JACK y el WAV sintético: 48 kHz, buffer de 1024 frames, 0 xruns y 0 comandos descartados durante 3206 callbacks. No había MiniLab conectado.
- Copia, pegado, crop y programación de un ritmo completo con los WAV del usuario: pendientes de validación manual/auditiva. No hay aún pruebas en el MacBookPro7,1 objetivo.

## Prueba funcional

- CARGAR abre el selector y asigna un WAV: PENDIENTE
- Waveform visible: PENDIENTE
- START por clic tras activar I: PENDIENTE de validación manual
- END por clic tras activar K: PENDIENTE de validación manual
- TOGGLE: segundo toque detiene: PENDIENTE
- ONE SHOT: reproduce hasta END: PENDIENTE
- GATE: Note Off detiene: PENDIENTE
- LOOP: repite START–END: PENDIENTE
- PAUSA conserva las voces: PENDIENTE
- STOP detiene secuenciador, rebobina y silencia sus voces: PENDIENTE
- PANIC silencia todas las voces: PENDIENTE
- Destello MIDI y velocity visibles: PENDIENTE

## Revisión de grid, ASR y captura JACK — 2026-10-11

- Compilación Release y CTest tras el rediseño: 3/3 aprobadas. Se actualizaron las pruebas de hitboxes para la retícula de 8 px y se mantuvieron las pruebas de motor y SDL virtual.
- Revisión visual en ventana real de 960 × 760: logo proporcional, texto bitmap monoespaciado, pads y pasos de 4 × 4, botones y paneles alineados sin superposiciones. La onda conserva precisión por píxel independiente del grid.
- Captura desde `ALC3246 Analog:capture`: pad 2 (714752 frames) y pad 3 (528384 frames) grabados en memoria y con waveform visible. La selección `F6` cambió a `ALC3246 Analog:monitor`; no se confirmó contenido audible desde ese monitor.
- Esta sesión de prueba informó 5112 callbacks, 0 comandos descartados, 0 xruns de calentamiento y **1 xrun durante la sesión**. No se considera aprobada la estabilidad sostenida ni la experiencia en el MacBookPro7,1. El MiniLab no estaba conectado.
- La primera secuencia de teclas automatizada no detuvo la toma al primer intento; al enviar el mismo pad nuevamente se completó. Una repetición con el pad 3, enviando inicio y fin por separado, funcionó. La interacción manual aún debe validarse.
- Los sonidos de las dos tomas y los ajustes ASR todavía requieren escucha musical; estas pruebas solo verifican ruta de captura, estado y dibujo.

## Estabilidad

- Duración de sesión:
- Xruns durante calentamiento:
- Xruns durante sesión:
- Comandos descartados:
- Servidor desconectado inesperadamente:

## Observaciones

Anota aquí cualquier diferencia visual, corte audible o comportamiento inesperado.

## Revisión de captura segura y panel MIX — 2026-10-11

- CMake Release y CTest: 3/3 aprobadas. La prueba de motor cubre volumen, paneo y pitch, incluso el cambio de una voz activa; la prueba UI cubre hitboxes y atajos nuevos.
- Captura visual real de la ventana 960 × 768: retícula invisible, márgenes superior/inferior de 16 px, logo con letras más próximas y subtítulo separado. El clic en la cabecera F7 mostró correctamente VOL/PAN/PIT sin solapes.
- La ruta JACK de entrada aplica ganancia digital local de 0–100 % y la escucha opcional solo para fuentes MIC/IN. En esta revisión no se pudo completar de forma fiable una toma nueva mediante la automatización XWayland; la captura de audio y la ausencia de realimentación requieren prueba manual con el equipo físico.
- No se modificó la ganancia del dispositivo ni la configuración global de Ubuntu Studio Audio. Una señal ya recortada antes de OGRO no puede repararse bajando IN.
