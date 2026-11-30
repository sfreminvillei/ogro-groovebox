# OGRO: mapa de teclado M6

El objetivo es poder tocar y editar un ritmo con el teclado del portátil. La ventana muestra el estado; el control principal no depende del mouse una vez cargados los WAV.

| Acción | Teclas |
|---|---|
| Pads 1–16 | `1234 / qwer / asdf / zxcv` |
| Alternar interpretación y edición de pasos | `Tab` |
| En edición de pasos, activar/desactivar pads del paso seleccionado | `1234 / qwer / asdf / zxcv` |
| En edición de pasos, seleccionar paso anterior/siguiente | `←` / `→` o click en un paso |
| En edición de pasos, alternar el pad seleccionado en un paso directo | `Shift` + tecla del paso (`1234 / qwer / asdf / zxcv`) |
| Seleccionar pad anterior/siguiente | `↑` / `↓`; también `←` / `→` fuera de edición de pasos o marcadores |
| Reproducir/pausar secuenciador | `Espacio` |
| Stop y rebobinar el secuenciador | `T` |
| Panic: callar todas las voces | `P` |
| Reiniciar al paso 1 sin callar | `Shift+R` |
| Tempo ±5 BPM | `-` / `+` |
| Limpiar el paso seleccionado en edición / patrón del pad en interpretación | `Backspace` o `Delete` |
| Vaciar audio y patrón del pad activo | `Shift+Backspace` o `Shift+Delete` |
| Cargar/reemplazar WAV en pad activo | `O` |
| Marcar pad origen para copiar / pegar en pad seleccionado | `F2` / `F3` |
| Recortar audio en memoria entre START y END | `F4` |
| Armar/desarmar grabación de pad vacío | `F5` |
| Elegir fuente de captura JACK (MIC/IN/SYS) | `F6` |
| Subir/bajar ganancia digital de la fuente | `.` / `,`; `Shift` para paso grande |
| Activar/desactivar monitoreo MIC/IN | `F12` |
| Iniciar/detener toma | Tecla del pad vacío; la misma tecla para detener |
| Alternar panel ASR / MIX | `F7` |
| Elegir uno de los tres parámetros del panel | `F11` |
| Ajustar valor seleccionado | `PageDown` / `PageUp`; `Shift` para paso grande |
| Cambiar ONE SHOT → TOGGLE → GATE → LOOP | `M` |
| Activar/desactivar edición de START | `I` |
| Activar/desactivar edición de END | `K` |
| Mover el marcador activo | `←` / `→` |
| Mover un paso fino de la escala de edición | `Shift+←` / `Shift+→` |
| Zoom - / + / reset | `F9` / `F10` / `F8`; también `[` / `]` / `0` |
| Ver/ocultar ayuda | `F1` |
| Salir | `Escape` |

Cada uno de los 16 pasos guarda qué pads deben sonar. `Tab` entra en edición; selecciona el paso con `←/→` o un clic y pulsa los pads deseados para encenderlos/apagarlos en ese paso. Los pads naranjas muestran el contenido del paso seleccionado. Para un kick a negras: entra en edición, selecciona el pad de kick con `↑/↓` y pulsa `Shift+1`, `Shift+Q`, `Shift+A` y `Shift+Z` (pasos 1, 5, 9 y 13). `Tab` vuelve a interpretación normal.

Para ajustar la onda, pulsa `I` (START) o `K` (END); solo mientras ese modo esté activo un clic en la onda mueve el marcador correspondiente. Las flechas izquierda/derecha también lo mueven; `Shift` da el paso fino. Pulsa de nuevo la misma tecla para salir. La línea amarilla sigue la reproducción del sample seleccionado. El zoom afecta la vista, no los datos de audio.

`F2` marca el pad de origen. Selecciona otro pad con `↑/↓` y pulsa `F3` para copiar el audio y sus ajustes START/END/modo, envolvente y mezcla; el patrón rítmico del destino se conserva. El contenido se lee del origen al pegar; si se reemplaza o vacía el origen antes, hay que volver a pulsar `F2`. `F4` convierte el tramo START–END del pad activo en un nuevo sample en memoria, reinicia los marcadores al rango completo y conserva el modo, envolvente, mezcla y patrón. Ni copiar ni recortar modifican el WAV original del disco. Aún no hay undo ni guardado de sesión: conserva el WAV original para poder deshacer un recorte.

Los tres botones F2 COP, F3 PEG y F4 CROP encima de la onda realizan las mismas acciones con mouse.

En modo GATE, el sonido se apaga al soltar la tecla o el pad del mouse. En ONE SHOT llega hasta END aunque se suelte. En TOGGLE, el segundo toque apaga. LOOP repite START–END y el segundo toque apaga. Los cambios de START/END se calculan en una escala de 65 535 posiciones normalizadas; el zoom alcanza aproximadamente 64×.

`Backspace`/`Delete` borra todo el paso seleccionado durante edición o todos los pasos del pad activo durante interpretación; `VAC` o `Shift+Delete` retira el audio del pad de la memoria y borra su patrón. Ninguno borra el archivo WAV del disco.

Para grabar, pulsa `F6` hasta elegir la fuente deseada y `F5` para armar. `MIC` suele ser una entrada física o de interfaz; `SYS` es un monitor de salida. MIC/IN comienzan con ganancia digital **IN 0 %** para evitar una grabación fuerte por sorpresa; súbela con `.` en pasos de 2,5 % (`Shift` da pasos de 10 %) hasta obtener nivel suficiente sin indicador `CLIP`. `F12` alterna la escucha directa de MIC/IN a través de OGRO; comienza apagada y se deshabilita para SYS para evitar un bucle. No actives escucha por altavoces si el micrófono puede realimentar. Pulsa un pad vacío para iniciar y vuelve a pulsar **ese mismo pad** para terminar. Un pad ocupado no se reemplaza. La toma se limita a 30 segundos y queda en memoria: se pierde al cerrar OGRO porque aún no existe guardado/exportación. Si el monitor `SYS` entrega silencio, comprueba las conexiones JACK/PipeWire de la aplicación que emite audio. OGRO solo conecta sus puertos de captura y no modifica el dispositivo de audio predeterminado.

IN no controla el preamplificador ni el volumen global de Ubuntu Studio. Si el convertidor del micrófono/interfaz ya entrega una señal recortada, una ganancia digital menor en OGRO bajará su volumen pero no quitará la distorsión: corrige el nivel en el dispositivo físico.

La envolvente de cada pad tiene attack (ATK), nivel sostenido (SUS) y release (REL). `F7` alterna esta página con MIX: volumen del pad (VOL, 0–100 %, predeterminado 100 %), balance izquierda/derecha (PAN, L100–R100, centro predeterminado) y transposición (PIT, −24 a +24 semitonos, predeterminado 0). `F11` cambia entre los tres parámetros de la página visible; `PageUp`/`PageDown` ajusta y `Shift` acelera. Los botones del panel hacen el mismo ajuste con mouse. El pitch cambia tanto la altura como la duración de reproducción: aún no hay time stretch independiente. Los valores predeterminados de ASR (ATK 0 ms, SUS 100 %, REL 0 ms) conservan el comportamiento inmediato anterior.

La ejecución sin pantalla todavía es parcial: `--sequence` ofrece transporte y edición básica en terminal, y `--gui` acepta WAV preasignados como argumentos, pero el selector `O` sigue siendo gráfico y aún no hay guardado/carga de sesiones. El siguiente hito debe compartir un mismo mapa de comandos entre terminal, GUI y MIDI, incorporar un navegador de archivos por teclado y guardar proyectos. Hasta entonces no se debe presentar OGRO como una estación completa sin pantalla.
