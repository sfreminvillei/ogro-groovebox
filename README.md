# OGRO Groovebox

OGRO es una groovebox ligera para Linux, escrita en C++17. Combina un sampler de 16 pads, secuenciador de 16 pasos, interfaz SDL2, entrada MIDI por JACK y audio mediante JACK/PipeWire. El equipo objetivo es un MacBookPro7,1 con Core 2 Duo P8800.

**Versión del código:** `0.6.0-m6-alpha` (paquete del 11 de octubre de 2026, con cambios de grid, mezcla y captura). M0–M4 están aprobados; M5/M6 están integrados en esta alpha. La prueba musical completa y las mediciones en el equipo objetivo siguen pendientes. Consulta la [ruta de producto](docs/ROADMAP.md) y los [resultados M6](docs/benchmarks/M6_ALPHA_RESULTS.md).

## Funciones de esta versión

- 16 pads con reproducción `ONE SHOT`, `TOGGLE`, `GATE` y `LOOP`; carga WAV sin reiniciar.
- Forma de onda con zoom, marcadores START/END, recorte en memoria y playhead.
- Secuenciador de 16 pasos, transporte, BPM de 40 a 240 y edición con teclado o mouse.
- Grabación JACK en pads vacíos (hasta 30 segundos, solo en memoria), ganancia y monitor de entrada.
- Envolvente ASR y mezcla por pad: volumen, balance y pitch.
- Control simultáneo por teclado, mouse y Arturia MiniLab.

Los controles completos están en [KEYBOARD_WORKFLOW.md](docs/KEYBOARD_WORKFLOW.md); el diseño de la interfaz, en [UX_GRID.md](docs/UX_GRID.md). El guardado de sesiones, la exportación y otras funciones de M7/M8 siguen pendientes.

## Compilar desde una clonación limpia

Requiere Linux, compilador C++17, CMake 3.18+, `pkg-config` y los paquetes de desarrollo de JACK, libsndfile y SDL2. En Debian/Ubuntu:

```bash
sudo apt update
sudo apt install build-essential cmake pkg-config libjack-jackd2-dev libsndfile1-dev libsdl2-dev
git clone https://github.com/sfreminvillei/ogro-groovebox.git
cd ogro-groovebox
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/ogro --version
```

Los tres tests de CTest son `cli_version`, `core_self_test` y `ui_self_test`. El último usa un driver SDL de prueba y no necesita una pantalla. La compilación y esos tests pueden correr en Codex Cloud; la prueba de audio, MIDI y GUI real necesita un host Linux con JACK/PipeWire y dispositivos adecuados.

Para usar la interfaz, instala también `pipewire-jack` y `zenity` o `yad`, inicia PipeWire/JACK y ejecuta:

```bash
./run-ogro.sh
```

El script inicia `--gui` por defecto. También puedes pasar opciones de línea de comandos, por ejemplo `./run-ogro.sh --probe 60`. Se puede ejecutar `./build/ogro --help` para ver las opciones disponibles.

## Trabajar desde Codex Cloud

Conecta este repositorio a un entorno Codex Cloud. La preparación consiste en instalar los paquetes de desarrollo anteriores; el comando de verificación es:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --parallel 2 && ctest --test-dir build --output-on-failure
```

Las tareas de código deben conservar las restricciones de tiempo real del callback JACK. Las decisiones previas están documentadas en [`docs/adr/`](docs/adr/); los hitos y límites del producto están en [`docs/`](docs/). Los resultados de pruebas de hardware anteriores describen ese entorno concreto y no sustituyen una nueva validación.

## Origen del código

Esta publicación parte de `OGRO-groovebox-2026-10-11-grid-mix-capture.zip`, el paquete más reciente de la carpeta de proyecto facilitada. Se importaron fuentes, cabeceras, documentación, configuración de VS Code y script de ejecución. Los directorios `build/` e `install/` del paquete contenían resultados generados para otra máquina y se excluyeron del repositorio.
