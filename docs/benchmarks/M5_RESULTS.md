# Resultados de validación M5

Fecha: pendiente

## Construcción

- [ ] CMake encontró JACK, libsndfile y SDL2.
- [ ] Compilación terminada.
- [ ] Las tres pruebas de CTest aprobaron.
- Versión esperada: `ogro 0.5.0-m5`.

## Prueba visual

- [ ] La ventana abre completa y legible.
- [ ] Redimensionar la ventana conserva las proporciones.
- [ ] Los pads disponibles están activos y los no cargados aparecen atenuados.
- [ ] El pad seleccionado se distingue claramente.
- [ ] Los pasos activos cambian de color.
- [ ] El playhead avanza y se distingue de los pasos activos.
- [ ] BPM, MIDI, voces y xruns son legibles.

## Prueba funcional

- [ ] Click en un pad lo selecciona y dispara su WAV.
- [ ] Click en un paso lo activa/desactiva.
- [ ] Play/pausa funciona.
- [ ] Reiniciar devuelve el transporte al primer paso.
- [ ] Los botones `-` y `+` cambian el BPM.
- [ ] Limpiar borra solamente el patrón del pad seleccionado.
- [ ] MiniLab funciona simultáneamente con la GUI.
- [ ] `Escape` y cerrar la ventana terminan limpiamente.

## Resumen M5

Pegar aquí la salida completa de `Resumen M5`.

## Resultado

- [ ] APROBADO con perfil limpio de 48 kHz / 1024 frames.
- [ ] REQUIERE AJUSTES.

Observaciones:

- Realizar la prueba con cargador, modo presentación y sin interacción gráfica concurrente.
