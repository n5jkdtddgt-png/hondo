# Pruebas

Hondo 1.0.0, binario universal (arm64 y x86_64), 31 de diciembre de 2026, MacBook Air con macOS 27.3.1. Salvo donde se indica Windows, todo se ha medido con el binario de macOS.

## Resumen

| Prueba | Resultado |
|---|---|
| `hondo_dsp_tests` | 61 comprobaciones, 0 fallos |
| `hondo_ui_tests` | 64 comprobaciones, 0 fallos |
| `hondo_host check` (carga el VST3 desde fuera, como un DAW) | 0 fallos |
| pluginval, nivel 10 (el máximo), VST3 | SUCCESS |
| `auval -v aufx Hndo VdAu`, AU | AU VALIDATION SUCCEEDED |
| FL Studio 2026 en macOS | Carga, procesa y responde a los controles (detalle abajo) |
| Windows Server 2022 x64, en GitHub | Compila; pasan las tres pruebas (DSP, interfaz y host) y pluginval nivel 10 |
| **FL Studio en Windows** | **Sin probar** |
| **Comparación con RBass** | **Sin hacer: no está instalado** |

## Motor de audio

| Qué se mide | Valor |
|---|---|
| Bypass a 44,1 / 48 / 88,2 / 96 / 192 kHz | Bit a bit idéntico, con la latencia compensada |
| Armónicos 2 a 6 frente a la teoría | Desviación de 0,2 a 0,3 dB |
| Mayor resto por encima del 6.º armónico | −94,6 dBFS |
| Tono diferencia con dos notas (45 y 62 Hz) | −100 dB bajo los armónicos |
| Aliasing de 5 a 20 kHz, 44,1 kHz, Frequency 256 | −155,7 dBFS |
| Diferencia de sonido entre frecuencias de muestreo | 0,001 dB como máximo |
| Ruido fuerte con Intensity a +24 | Nunca pasa de −0,1 dBFS |
| Panorama de 12 dB | Sigue siendo de 12 dB en los armónicos |
| Mono frente a estéreo con canales iguales | Idénticos |
| NaN, infinito y 1e20 en la entrada | Se recupera |
| Bloques de 1 y de 4096 muestras | Mismo audio |
| Reservas de memoria en el hilo de audio, 2000 bloques | 0 |
| CPU, estéreo, 48 kHz, bloques de 128 | 0,2 a 0,55 % de un núcleo, según la ejecución |

La automatización (barridos y saltos de Frequency, Intensity, Output, Original Bass y Bypass) se mide por la curvatura de la onda frente a la señal estática. Ningún salto supera el umbral que delataría un clic.

## Material musical

Los siete audios son sintéticos y los genera `Tools/make_test_audio.py`: bombo, 808, bajo sintetizado, bajo acústico, voz, mezcla y una fuente sin graves. No son grabaciones reales. Cada preset se pasa por el VST3 y se mide:

- **Volumen**: cambio de sonoridad (ponderación K de BS.1770). Cerca de 0 significa que al comparar con bypass no engaña el volumen.
- **Altavoz pequeño**: cambio de nivel tras quitar lo que hay bajo 150 Hz (24 dB/oct).

| Preset | Material | Volumen (dB) | Altavoz pequeño (dB) | Pico (dBFS) |
|---|---|---|---|---|
| Default | Bajo sintetizado | +0,3 | +0,6 | −7,1 |
| Kick Body | Bombo | 0,0 | +0,7 | −6,6 |
| Kick No Sub | Bombo | +0,2 | +1,9 | −7,3 |
| 808 On Phones | 808 | +0,1 | **+24,0** | −3,6 |
| Synth Bass | Bajo sintetizado | −0,1 | +1,1 | −7,8 |
| Electric Bass | Bajo acústico | 0,0 | +1,5 | −8,3 |
| Upright Bass | Bajo acústico | −0,1 | +0,9 | −8,3 |
| Vocal Chest | Voz | −0,3 | −0,2 | −7,7 |
| Mix Floor | Mezcla | −0,2 | −0,2 | −3,2 |
| Thin Source | Fuente sin graves | 0,0 | +1,2 | −12,2 |
| Five-Inch Speaker | Mezcla | +0,1 | +1,5 | −5,7 |

El 808 casi puro es el caso donde más se nota: antes no quedaba casi nada por encima de 150 Hz. En material que ya tiene armónicos propios el cambio de nivel es pequeño; en voz y mezcla completa esta medida no muestra ganancia.

![Espectros antes y después](img/espectros.png)

## FL Studio 2026, macOS

Comprobado:

- El gestor de plugins encuentra el VST3 y el AU sin errores, como efectos.
- Los dos cargan a la vez en la misma pista del Mixer y procesan un patrón de bombo.
- La ventana se dibuja bien; los medidores, el visor de armónicos y la nota detectada se mueven con el audio.
- Frequency e Intensity cambian en directo, y *Peak guard* se enciende al llegar al techo.
- FL ofrece los cinco parámetros para automatizar: Frequency, Intensity, Original Bass, Output y Bypass.

Sin comprobar dentro de FL: una curva de automatización en reproducción, y guardar y reabrir un proyecto. Las dos cosas sí pasan en el host de pruebas, en pluginval y en auval.

## Windows

Se compila con Visual Studio 2022 en cada cambio de código. Además de las pruebas, se comprueba que el plugin no depende de las librerías de Visual C++, para que cargue en un PC que no las tenga. Las tablas de material musical y de CPU no se han repetido allí.

## Instalador de macOS

Probado en el Mac de desarrollo, por línea de comandos y con la ventana del instalador: no pide contraseña, deja los dos plugins idénticos a los originales y con la firma intacta, y se puede instalar encima. Después pasan el host de pruebas y auval. No se ha probado en otro Mac, ni tras descargarlo con un navegador.

## Lo que falta por probar

1. **FL Studio en Windows, y Windows 10/11 de escritorio.** El VST3 se ha compilado y validado en un servidor de GitHub. El instalador se crea sin errores, pero no se ha ejecutado, y tampoco `build-windows.bat`.
2. **RBass.** Con una copia legítima, usa la misma pista en los dos, iguala el volumen con Output y ajusta Intensity de oído: las escalas no tienen por qué coincidir.
3. **Escucha crítica.** Todo lo anterior son mediciones. Los presets están ajustados por medida, no de oído ni con grabaciones reales.
4. **Otros DAW.** Solo FL Studio.

## Repetir las pruebas

```bash
ctest --test-dir build --output-on-failure
```

```bash
python3 Tools/make_test_audio.py audio
```

```bash
python3 Tools/measure_audio.py build/hondo_host_artefacts/Release/hondo_host build/Hondo_artefacts/Release/VST3/Hondo.vst3 audio
```

Los scripts de `Tools` necesitan numpy, scipy y matplotlib.
