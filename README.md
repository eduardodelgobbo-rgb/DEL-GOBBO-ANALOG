# Del Gobbo Analog v1.0

Saturador con modos TAPE, TUBE y CONSOLE.

**Estado:** el DSP está probado (`Tests/dsp_tests.cpp`). El código JUCE (plugin e
interfaz) **todavía no se compiló ni se probó en ningún DAW**.

## Qué formato usa cada equipo

| Equipo                    | Formato           |
|---------------------------|-------------------|
| DP 11, Windows 11         | VST3              |
| DP 11, Mac                | VST3 (o AU)       |
| DP 9, Mac                 | AU (DP 9 no carga VST3) |
| DP 9, Windows             | no compatible     |

## Compilar en Windows 11

1. Instalar Visual Studio 2022 (carga "Desarrollo para el escritorio con C++"), CMake y Git.
2. En la carpeta del proyecto:

       cmake -B build -A x64
       cmake --build build --config Release
       ctest --test-dir build -C Release

3. Copiar `build\DelGobboAnalog_artefacts\Release\VST3\Del Gobbo Analog.vst3`
   a `C:\Program Files\Common Files\VST3\`.

La primera configuración descarga JUCE (necesita internet).

## Compilar para Mac

Para que corra en **OS X 10.11** hay que compilar con **Xcode 12.4 a 13.4.1**.
Las versiones más nuevas no generan binarios para 10.11. Esos Xcode no se instalan
en un 10.11: hace falta una Mac con un macOS posterior (por ejemplo Monterey con
Xcode 13.4.1) y después copiar el plugin a la Mac vieja.
También hace falta CMake 3.22 o posterior y Git.

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ctest --test-dir build

Si solo se necesita macOS 10.13 o posterior, sirve un Xcode actual agregando
`-DCMAKE_OSX_DEPLOYMENT_TARGET=10.13`.

Copiar desde `build/DelGobboAnalog_artefacts/Release/`:

- `VST3/Del Gobbo Analog.vst3` → `~/Library/Audio/Plug-Ins/VST3/`
- `AU/Del Gobbo Analog.component` → `~/Library/Audio/Plug-Ins/Components/`

Validar el AU: `auval -v aufx Dga1 Dgbb`

Si el plugin se copió desde otra máquina o se descargó y macOS lo bloquea:

    xattr -dr com.apple.quarantine "ruta/al/plugin"
    codesign --force --deep --sign - "ruta/al/plugin"

## Compilar sin instalar nada (GitHub Actions)

Subir esta carpeta a un repositorio de GitHub. El flujo `.github/workflows/build.yml`
genera Windows (VST3) y Mac (VST3 + AU, **10.13 o posterior, no 10.11**) como
archivos descargables.

## Controles

- **Drive 0-10:** ganancia hacia la saturación (TAPE hasta 24 dB, TUBE 30 dB,
  CONSOLE 18 dB), con compensación parcial de volumen. En 0 todavía hay color.
- **Mix:** 0 % seco, 100 % procesado. En 0 % la señal pasa igual por el filtro de
  sobremuestreo.
- **Output:** -24 a +24 dB, afecta la mezcla final.
- **Tape Speed:** solo TAPE. 7.5 ips: más graves (50 Hz) y menos agudos;
  15 ips: intermedio; 30 ips: más abierto.
- **VU:** mide la salida. 0 VU = senoidal con pico a -18 dBFS.
- Doble clic en una perilla vuelve al valor inicial.

La saturación es un modelado propio simplificado, no una emulación de un equipo concreto.
Usa sobremuestreo 4x e informa su latencia al DAW.

## Licencia de JUCE

JUCE se distribuye bajo AGPLv3 o licencia comercial. Para uso propio no hay
problema; antes de vender o distribuir el plugin, revisar https://juce.com
