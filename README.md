# OG-300X — Analog Guitar Synthesizer

**Desarrollador:** ICONICO · **Formatos:** VST3 (Windows / macOS universal / Linux), AU (macOS) y Standalone · **Framework:** JUCE 8 (C++17)

Sintetizador de guitarra analógico inspirado en la arquitectura del Roland GR-300 (1980), que trabaja
**directamente sobre el audio mono de la guitarra** (sin MIDI): tracking por Schmitt trigger + cruce por cero,
VCOs sincronizados (Saw / Trapezoid, Duet, Octave, Fuzz Blend), filtro de escalera de 4 polos tipo IR3109,
LFO, Hex Fuzz, chorus BBD estéreo, limitador de salida y oversampling 4x.

![preview](docs/preview.png)

> `docs/preview.png` es un render **real** del editor compilado (generado por `tools/PreviewRender.cpp`).

## Compilar

Requisitos: CMake ≥ 3.22 y un compilador C++17 (Visual Studio 2022 o superior / Xcode / GCC). JUCE 8.0.18 se descarga solo.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target OG300X_VST3
```

Resultado: `build/OG300X_artefacts/Release/VST3/OG-300X.vst3`

### macOS
Binario universal (Apple Silicon + Intel), macOS 11 o superior. El workflow lo firma *ad-hoc* (obligatorio en Apple Silicon).
Instalación: copia `OG-300X.vst3` a `~/Library/Audio/Plug-Ins/VST3/` y `OG-300X.component` (AU, para Logic/GarageBand) a
`~/Library/Audio/Plug-Ins/Components/`. Al descargar el zip desde GitHub macOS lo marca como "en cuarentena"; quítalo con:
```bash
xattr -cr ~/Library/Audio/Plug-Ins/VST3/OG-300X.vst3 ~/Library/Audio/Plug-Ins/Components/OG-300X.component
```
Para distribuirlo públicamente sin ese paso hace falta firmar con un *Developer ID* y notarizar (cuenta Apple Developer).

#### Si GitHub no asigna runner de macOS
Error típico: *"The job was not acquired by Runner of type hosted even after multiple attempts"* / *"Due to capacity constraints..."*.
No es un fallo del proyecto: GitHub tiene poca capacidad de macOS. Todo está en **un solo archivo**, `.github/workflows/build.yml`:
- Prueba **tres runners en cadena** (`macos-15` → `macos-15-intel` → `macos-26`); cualquiera genera el binario universal.
- Windows y el release **no dependen de Mac**: si no hay runner de macOS, el release sale igualmente con Windows.
- Para relanzar **solo macOS**: Actions → *Build OG-300X* → *Run workflow* → marca `only_macos`.

Alternativa sin depender de GitHub, en cualquier Mac con Xcode y CMake:
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target OG300X_VST3 OG300X_AU --parallel 4
# resultado: build/OG300X_artefacts/Release/{VST3,AU}
```

### ¿Dónde está el `.dll`?
En Windows un plugin VST3 **es** una DLL con extensión `.vst3`:
`OG-300X.vst3/Contents/x86_64-win/OG-300X.vst3`. Copia la carpeta `OG-300X.vst3` completa a
`C:\Program Files\Common Files\VST3\`. No hace falta renombrarla a `.dll`.

### Herramientas de desarrollo
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DOG_BUILD_TOOLS=ON
cmake --build build --target OG300XEngineTest OG300XPreview
./build/OG300XEngineTest_artefacts/Release/OG300XEngineTest            # verifica el tracking de pitch
xvfb-run -a ./build/OG300XPreview_artefacts/Release/OG300XPreview docs/preview.png 2   # renderiza la GUI
```

## Comportamiento al abrir
El plugin abre en el patch **Default** (todos los controles de sonido en sus valores por defecto) para explorar las perillas.
Los presets empiezan al pulsar `>` (01 - Metheny Lead). `<` desde Default salta al 24. El menú del display incluye "Default".

## Estabilidad en directo (sin silencios ni cancelaciones)
- **Puerta con histéresis y hold:** umbral de apertura -70…-45 dB según *Tracking Sens*, cierre 9 dB más abajo y 150 ms de hold; la nota ya no se corta en sustains largos.
- **Guarda de fundamental:** el VCF nunca se cierra por debajo de 1,25 × la nota detectada, aunque Cutoff/Env/Key Track estén al mínimo.
- **VCO sincronizado en fase** con la fundamental de la guitarra (como el GR-300): el sinte y la señal seca (*Direct Dry Blend*) no baten ni se cancelan.
- **Estéreo -> mono seguro:** si el host entrega un canal vacío o en contrafase se usa el más fuerte, en vez de sumar y cancelar.
- **Protección NaN/Inf** en entrada, filtro, limitador y salida: un valor corrupto nunca deja el audio mudo.
- **CPU:** tanh racional y coeficientes a ~22 kHz; el motor con oversampling 4x usa ~1,5 % de un núcleo, sin riesgo de xruns por carga.
- `OG300XEngineTest` verifica todo esto (tracking, silencios, cancelación de fase, robustez, CPU) y se ejecuta en CI.

## Estructura
| Archivo | Contenido |
|---|---|
| `Source/SynthEngine.*` | Motor DSP (sin asignaciones en el hilo de audio) |
| `Source/PluginProcessor.*` | Parámetros (APVTS), oversampling 4x, latencia, medidores |
| `Source/PluginEditor.*` | GUI 700×400 (fondo vectorial + controles interactivos) |
| `Source/CustomLookAndFeel.h` | Perillas, interruptores, LEDs, medidores, display de presets |
| `Source/PresetManager.*` | 24 presets de fábrica embebidos + presets de usuario `.og300x` (XML) |
| `Assets/logo.png` | Logo original de la marca (wordmark + cerebro), incrustado en el binario |
| `tools/` | Render de preview y test offline del motor |
| `.github/workflows/build.yml` | CI completo en un solo archivo (Windows / macOS / Linux / release) |

## Interfaz
Perillas: arrastre vertical, rueda del ratón, **doble clic = reset**, **Shift = ajuste fino**.
Interruptores: clic o arrastre. Selector de presets: clic en la pantalla (menú), `<` `>`, SAVE / LOAD.

## Notas de diseño
- **Sin MIDI:** el pitch se obtiene del audio. Entrada mono (si el host da estéreo se suma a mono), salida estéreo.
- **TRACKING FAST / SMOOTH** sustituye al antiguo botón MIDI/AUDIO.
- **POLY / MONO MODE:** Mono = guarda anti-salto de octava (3 ciclos de confirmación en Smooth); Poly = re-enganche inmediato
  y release de envolvente más largo. Con una única señal mono el tracker sigue siendo monofónico.
- **Limitador:** brickwall de ataque instantáneo (techo −0,5 dBFS), sin latencia añadida.
- **Latencia:** con Oversampling 4x se reporta al host la latencia del filtro polifase IIR.
- Presets de fábrica en una tabla compilada dentro del binario; los de usuario se guardan como XML en
  `%APPDATA%/ICONICO/OG-300X/Presets`.
