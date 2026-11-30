# Reporte de construcción OGRO M5

## Alcance implementado

- Ventana SDL2 de 960 × 640 con escalado lógico y tamaño ajustable.
- Renderizado 2D propio sin SDL_ttf, fuentes externas ni aceleración 3D obligatoria.
- Cuadrícula de 16 pads con selección y disparo mediante mouse.
- Editor visual de 16 pasos para el pad seleccionado.
- Play/pausa, reinicio, limpieza, selección de pad y tempo 40–240 BPM.
- Playhead visual sincronizado con el estado publicado por el motor de audio.
- Estado visible de MIDI, voces activas y xruns de sesión.
- Teclado de computadora y Arturia MiniLab disponibles simultáneamente.
- Todos los modos de terminal M0–M4 continúan disponibles.

## Arquitectura

`UiModel` contiene exclusivamente el estado de presentación: pad seleccionado, patrones visibles, tempo y transporte. `SdlInterface` traduce mouse/teclado a acciones y dibuja snapshots atómicos del motor. La interfaz no entra en el callback JACK.

Los comandos musicales siguen atravesando la cola SPSC existente. El callback no llama SDL2, no dibuja, no imprime y no bloquea. El renderer se actualiza aproximadamente a 30 frames por segundo desde el hilo principal.

## Compatibilidad con el hardware objetivo

- SDL2 puede usar renderer acelerado o caer automáticamente a software.
- No se utiliza SDL2_ttf ni se cargan fuentes desde disco.
- No se usa OpenGL; la GPU nouveau y OpenGL 3.3 no son un requisito.
- La resolución lógica evita recalcular el diseño al cambiar el tamaño de ventana.

## Validación previa a la entrega

- Compilación C++17 sin advertencias con `-Wall -Wextra -Wpedantic -Wconversion -Wshadow`.
- Autopruebas M0–M4 conservadas.
- Pruebas nuevas del modelo visual y de las áreas interactivas.
- `--ui-self-test` crea y renderiza la ventana mediante el driver SDL2 virtual.
- AddressSanitizer y UndefinedBehaviorSanitizer aprobaron las autopruebas de núcleo e interfaz.

## Estado

M5 está implementado y validado localmente. Falta su aprobación visual y de estabilidad JACK en el MacBookPro7,1.
