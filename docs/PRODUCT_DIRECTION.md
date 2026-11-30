# Dirección de producto: OGRO como instrumento compacto

## Identidad recuperada

Los ADR y el roadmap del proyecto describen OGRO como una groovebox nativa y ligera: audio y reloj de secuenciador en JACK/PipeWire, vista SDL2 separada del motor, memoria fija en el callback y evolución musical de Duende Aerodinámico sin navegador. El MacBookPro7,1 con Core 2 Duo P8800 es el equipo de referencia. La meta de esta dirección es una sesión tocable con teclado del portátil, control MIDI opcional y pantalla prescindible una vez preparado el proyecto.

## Referencias e inferencias

- La [categoría oficial de Novation](https://novationmusic.com/categories/samplers-grooveboxes) reúne máquinas de ritmo, secuenciación, síntesis y sampling bajo el concepto de groovebox; la [MC-707 de Roland](https://www.roland.com/CA/products/mc-707/) también combina generador de sonido, secuenciador y sampler. Por eso «OGRO Groovebox» es un nombre suficiente para el sampler actual y los sintetizadores previstos. Esta es una decisión de marca inferida de esos ejemplos, no una definición obligatoria del término.
- El [manual oficial de Koala](https://manual.koalasampler.com/mobile/4-sample/) documenta edición START/END con zoom, ONE SHOT frente a reproducción mientras se mantiene pulsado, bucles y un modo cromático para tocar un sample como instrumento. De ahí tomamos el flujo directo pad → sample → recorte → interpretación, no su interfaz táctil.
- El [tutorial oficial de MPC Sample](https://www.akaipro.com/guides/mpc-sample/tutorial.htm) separa selección de pad, edición de sample y controles de reproducción. Ese orden inspira un mapa de modos pequeño y estable en OGRO.
- La [información oficial de MPC Beats](https://www.akaipro.com/sounds-and-software/software/os/) sitúa el secuenciador y la producción de beats como núcleo del software. OGRO debe alcanzar ese flujo básico antes de añadir una biblioteca grande de efectos o instrumentos.

Estas son decisiones de diseño para OGRO, no afirmaciones de compatibilidad con Koala o MPC.

## Funciones de Koala que conviene adaptar

El [manual oficial de Sample de Koala](https://manual.koalasampler.com/mobile/4-sample/) documenta copiar/intercambiar/combinar samples, crop, zoom, marcadores y teclado cromático; el [manual de Sequence](https://manual.koalasampler.com/mobile/5-sequence/) muestra edición por grilla y acciones de secuencia. OGRO ya tiene copia básica pad→pad, crop en memoria, zoom, marcadores, grabación JACK en pads vacíos, envolvente ASR y snapshots de 16 pads por paso. Todavía faltan undo/redo, guardado de proyectos y grabaciones, intercambio/fusión, velocidad por nota, varias secuencias y arreglo de canción. Estas funciones deben implementarse de forma original, sin copiar código, recursos gráficos ni nombres comerciales protegidos.

Prioridad propuesta: (1) guardado/carga y undo no destructivo, antes de más operaciones de sample; (2) grabación de pasos por teclado y MIDI, velocity, swing y varias secuencias; (3) vista de canción con orden de patrones; (4) sampler cromático con nota raíz, transposición y Note Off; (5) efectos y síntesis ligera tras medir CPU y memoria en el Mac objetivo. Un editor de canción antes de persistencia permitiría armar una sesión que se perdería al cerrar, así que no debe presentarse como completo.

## Secuencia de desarrollo propuesta

1. **Control sin pantalla.** Unificar los comandos de GUI, terminal y MIDI: pad, paso, transporte, tempo, selección, START/END, zoom, cargar/vaciar y modos. Navegador de archivos por teclado, respuesta sonora breve al cambio de modo y un formato de sesión persistente. Prueba de aceptación: crear, guardar, cerrar y reabrir un ritmo sin mouse.
2. **Sampler melódico.** Añadir nota raíz, transposición por semitonos y por cents, rango de teclado y Note Off por voz. Reutilizar la interpolación ya presente; precomputar tablas y evitar asignaciones en el callback. El cambio simple de frecuencia altera duración y timbre, como en un sampler clásico; time stretch independiente quedaría para después. Prueba: tocar melodía cromática desde teclado y MIDI con latencia y voces estables.
3. **Patrones y canción.** Grabar pads/teclas, 16/32/64 pasos, velocidad, swing, varios patrones y cambio cuantizado; luego cadenas/escenas y exportación. Guardar de forma atómica el proyecto y las rutas de WAV antes de llamar a esto una sesión completa.
4. **Tres voces de síntesis sencillas.** Partir de un oscilador sustractivo (seno/diente/cuadrada con envolvente ADSR), una voz FM de dos operadores con índice y ratio, y una voz de ruido/percusiva con envolvente. Son tres *tipos* de instrumento sobre el mismo motor de voces, no tres motores independientes. Usar osciladores band limited o antialiasing simple cuando corresponda y medir CPU en el Core 2 Duo antes de añadir efectos.
5. **Entrega para el hardware.** Perfil de rendimiento 48 kHz/1024 frames primero, luego medir buffers menores; límite de memoria por proyecto; build Release reproducible. Linux usa PipeWire/JACK. Si más adelante se desea macOS nativo en ese MacBook, hará falta un backend de CoreAudio/CoreMIDI y revisar la versión de macOS soportada por SDL2; el código actual no ofrece ese backend.

El límite actual permite hasta 512 MiB decodificados por WAV y 1 GiB total, una política demasiado permisiva para dar por aprobada la experiencia en un Core 2 Duo. Antes de fijar límites menores o implementar streaming hay que medir con muestras reales y con la RAM del MacBookPro7,1. La carga asíncrona evita bloquear el dibujo de la GUI, pero no elimina el consumo de memoria durante la decodificación.

La captura M6 reserva fuera del callback un buffer estéreo para un máximo de 30 segundos; la conexión a fuentes `capture`/`monitor` se hace mediante puertos JACK del cliente OGRO. No se reemplazan componentes de Ubuntu Studio Audio. El siguiente incremento debe persistir las tomas y la sesión antes de ampliar edición destructiva. El [sistema visual de 8 px](UX_GRID.md) y la fuente monoespaciada son restricciones de diseño para toda nueva pantalla, incluidos navegador de proyectos, sintetizadores y vista de canción.

La revisión actual mantiene esa retícula como estructura invisible. El panel inferior alterna ASR y MIX para conservar la altura de la ventana; MIX incorpora volumen por pad, balance estéreo y transposición de ±24 semitonos sin time stretch. La ganancia de captura es digital y local a OGRO, con valor inicial cero para MIC/IN. El monitoreo es opt-in y no se permite al grabar el monitor del sistema, para evitar un bucle; tampoco se modifica la ganancia física del dispositivo. Una señal saturada antes de entrar al programa requiere corregirse en el micrófono o la interfaz.

## Restricciones de arquitectura

El callback de audio no abre archivos, no reserva memoria, no dibuja y no usa bloqueos. Carga/decodificación, guardado y generación de las vistas de onda ocurren fuera de él. Los mensajes hacia el motor deben seguir siendo pequeños y acotados. El zoom visual y la precisión de START/END no deben modificar el WAV original. La prueba decisiva de cada nueva función es musical y técnica: que pueda tocarse con el teclado, que se recupere la sesión y que no produzca xruns en el equipo objetivo.
