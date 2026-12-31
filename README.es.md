# Hondo

[English](README.md) · **Español**

Refuerzo de graves por armónicos. Hondo sigue la nota grave, crea sus armónicos 2 a 6 y los suma a la señal (o los pone en lugar del grave). El oído reconstruye la fundamental a partir de ellos, y el bajo se entiende en altavoces que no pueden reproducirlo.

[![Demo del 808 con y sin Hondo](Docs/demo/poster.png)](https://github.com/n5jkdtddgt-png/hondo/raw/main/Docs/demo/hondo-808-demo.mp4)

*Pulsa para descargar el vídeo de la demo (27 s, 2,3 MB): la misma base sin Hondo y con él, primero completa y después en un altavoz pequeño simulado.*

![Interfaz](Docs/img/interfaz.png)

VST3 y AU · macOS 12+ (Apple Silicon e Intel) · Windows 10/11 x64 (VST3) · mono, mono a estéreo y estéreo · 44,1 a 192 kHz

La filosofía de trabajo es la que documenta el manual público de Waves Renaissance Bass: Frequency, Intensity, Original Bass In/Out y salida. El algoritmo, el código, la gráfica, el nombre y los presets son propios. Hondo no está asociado a Waves ni suena idéntico a RBass: ver [Docs/DSP.md](Docs/DSP.md#límites-conocidos).

## Instalar

**macOS.** Abre `Hondo-1.0.0-macOS.pkg`. Instala el VST3 y el AU solo para tu usuario, sin pedir contraseña. No lleva firma de Apple, así que macOS lo bloquea la primera vez: ve a Ajustes del Sistema > Privacidad y seguridad y pulsa Abrir igualmente.

Para instalarlo a mano, descomprime `Hondo-1.0.0-macOS.zip`, copia `Hondo.vst3` a `~/Library/Audio/Plug-Ins/VST3` y `Hondo.component` a `~/Library/Audio/Plug-Ins/Components`, y quita la cuarentena una vez:

```bash
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Hondo.vst3 ~/Library/Audio/Plug-Ins/Components/Hondo.component
```

**Windows.** Ejecuta `Hondo-1.0.0-Windows-x64-Setup.exe`, o copia la carpeta `Hondo.vst3` a `C:\Program Files\Common Files\VST3`. No necesita nada más instalado. El instalador no lleva firma comercial, así que Windows SmartScreen puede avisar: Más información > Ejecutar de todas formas.

**FL Studio.** Options > Manage plugins > Find installed plugins. Hondo aparece como efecto; cárgalo en una pista del Mixer.

## Usar

1. **Frequency** (32 a 256 Hz): ponlo cerca de la fundamental o algo por encima. El visor muestra la nota detectada en violeta; la línea también se arrastra.
2. **Intensity** (−24 a +24 dB): nivel de los armónicos. A 0 dB tienen la misma energía que el grave del que salen. Empieza entre −12 y −4.
3. **Original bass**: *In* conserva el grave y suma los armónicos. *Out* quita lo que hay bajo Frequency (24 dB/oct) y deja solo los armónicos: más margen y menos trabajo para altavoces pequeños.
4. **Output** (−∞ a 0 dB): iguala el volumen antes de comparar.
5. **Botón de encendido**: bypass sin salto de tiempo. **A/B**: compara dos ajustes.

| Fuente | Frequency | Intensity | Preset |
|---|---|---|---|
| Bombo | 60 a 80 | −7 a −3 | Kick Body |
| 808 y sub | 60 a 80 | −6 a 0 | 808 On Phones |
| Bajo eléctrico | 90 a 110 | −10 a −6 | Electric Bass |
| Voz | 150 a 180 | −15 a −10 | Vocal Chest |
| Mezcla | 50 a 70 | −18 a −12 | Mix Floor |

Si suena áspero, baja Intensity. Si suena a medios en vez de a grave, baja Frequency. Si *Peak guard* se queda encendido, baja Output.

**Controles.** Arrastra; Mayús o Cmd/Ctrl para ajuste fino; doble clic para restablecer; clic en la cifra para escribir; rueda; clic derecho para el menú de automatización del DAW. La ventana se escala del 75 al 200 % desde la esquina o el menú de presets.

**MIDI.** Un efecto de este tipo no usa notas. Para mover un control con un mando, usa el enlace MIDI del DAW (en FL Studio, clic derecho en el parámetro > Link to controller).

**Presets.** Los tuyos se guardan en `~/Library/Audio/Presets/VD Audio/Hondo` (macOS) o `%APPDATA%\VD Audio\Hondo\Presets` (Windows).

## Compilar

CMake 3.22+ y un compilador C++17. JUCE 9.0.7 se descarga solo, o indica una copia con `-DHONDO_JUCE_PATH=...`.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --parallel && ctest --test-dir build --output-on-failure
```

Windows: `Installer\build-windows.bat` (Visual Studio 2022). Si está Inno Setup 6, crea también el instalador. `.github/workflows/build.yml` hace lo mismo en GitHub con cada cambio de código, sin necesitar un PC con Windows.

## Carpetas

| | |
|---|---|
| `Source/DSP` | Motor en C++ puro: `BassEngine`, `FrequencyProcessor`, `HarmonicGenerator`, `QuadratureNetwork`, `OutputLimiter`, `MeterBus` |
| `Source/Parameters`, `Source/Presets`, `Source/GUI` | Parámetros, presets y A/B, interfaz |
| `Tests` | DSP, interfaz, host VST3 externo y capturas |
| `Tools` | Diseño de la red de cuadratura, material de prueba, mediciones y vídeo de demostración |
| `Installer` | Instaladores de Windows (Inno Setup) y de macOS (`build-macos-pkg.sh`) |
| `Docs` | [Diseño del DSP](Docs/DSP.md) y [pruebas](Docs/PRUEBAS.md) |

## Licencia

Copyright (C) 2026 VD Audio. Hondo es software libre: puedes usarlo, modificarlo y redistribuirlo según la GNU Affero General Public License, versión 3 ([LICENSE](LICENSE)). Se ofrece sin ninguna garantía. Si distribuyes una versión modificada, tienes que ofrecer su código con la misma licencia.

Usa JUCE bajo AGPLv3, el SDK de VST3 y la tipografía Barlow Semi Condensed, entre otros: [THIRD_PARTY.txt](THIRD_PARTY.txt).

Waves y Renaissance Bass son marcas de Waves Audio Ltd., y VST es una marca de Steinberg Media Technologies GmbH. Se citan solo como referencia; Hondo no tiene relación con ellas.

Los códigos del fabricante (`VdAu`) y del plugin (`Hndo`) no deben cambiar: los proyectos guardados dejarían de encontrarlo. Si publicas una versión modificada, usa otro nombre y otros códigos.
