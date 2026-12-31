# Diseño del DSP

```
entrada ─┬─ paso bajo 24 dB/oct ─ red de cuadratura ─ armónicos 2..6 ─ dinámica ─ banda útil ─ Intensity ─┐
         │                                                                                                (+) ─ Output ─ protector ─ salida
         └─ señal intacta (In)  /  paso alto 24 dB/oct (Out) ─────────────────────────────────────────────┘
```

Doble precisión, sin memoria dinámica ni bloqueos en el hilo de audio.

## De la referencia al diseño

| Documentado en el manual de RBass | En Hondo |
|---|---|
| Freq, 32 a 256 Hz: bajo ella el grave se sustituye por armónicos | Igual, con cruce Linkwitz-Riley de 24 dB/oct |
| Original Bass In/Out | Igual |
| Intensity, −24 a +24 dB | Igual; 0 dB = misma energía que el grave (definición propia) |
| Gain, −∞ a 0 dB | Output |
| Medidores de grave original, armónicos y salida con pico retenido | Igual, más entrada y la nota detectada |
| Flujo de señal sin recorte | Protector de picos con anticipación a −0,1 dBFS |

El manual no publica qué armónicos genera, sus proporciones, las pendientes ni las constantes de tiempo. Todo eso es diseño propio.

## Generador de armónicos

Dos cadenas de cuatro filtros pasa-todo convierten el grave en una señal analítica `z = A·e^{jφ}` (error de fase bajo 0,1° de 16 a 640 Hz). La potencia `z^n` gira n veces más deprisa: `Re(z^n)` es el armónico n y nada más.

- **Sin continua, sin fundamental añadida y sin tonos diferencia**, lo que un recortador o un rectificador sí produce y suena a barro.
- **Timbre independiente del nivel**: cada potencia se divide por la envolvente (ataque 3 ms, relajación 30 ms) elevada a n−1.
- **Pico bajo**: las fases de los cinco parciales están optimizadas. La suma tiene un pico de 1,02 veces el del grave, frente a 1,97 con fases alineadas.

Amplitudes relativas de 2 a 6: 0 / −1,4 / −5,2 / −9,9 / −14,9 dB. Pesan más los armónicos bajos, que son los que fijan el tono percibido. Después, un paso alto en Frequency y un paso bajo en 8 × Frequency, ambos de 12 dB/oct.

**Dinámica.** En graves, la sonoridad crece más deprisa con el nivel que en medios. Una expansión suave (de 1,25:1 a 32 Hz a 1,08:1 a 256 Hz, con referencia en −18 dBFS) lo compensa. Es una aproximación a la separación de las curvas isofónicas, no una tabla exacta. La ganancia es común a los dos canales, así que la imagen estéreo no se mueve.

## Aliasing: por qué no hay sobremuestreo

El sobremuestreo hace falta cuando la no linealidad crea armónicos sin límite. Aquí el orden máximo es 6 y la entrada está limitada a la región de Frequency, de modo que el resultado acaba hacia 1,5 kHz. Medido a 44,1 kHz en el peor caso, la mayor línea entre 5 y 20 kHz queda a −155 dBFS. Sobremuestrear solo añadiría latencia y CPU.

## Protector y latencia

Limitador con anticipación, techo de −0,1 dBFS de pico de muestra. Por debajo del techo no toca la señal. Latencia: 64 muestras a 44,1/48 kHz, 128 a 88,2/96 y 256 a 192, declarada al DAW y constante, también en bypass.

## Límites conocidos

- **No se ha comparado con RBass.** No estaba instalado en el equipo de desarrollo. No se puede afirmar equivalencia sonora; el mismo número de Intensity puede no dar el mismo nivel.
- Los armónicos llegan unos milisegundos después del ataque (filtros y red de cuadratura a 50 Hz: del orden de 10 ms). El ataque original pasa sin retraso.
- La nota del visor es una sola: con acordes graves muestra un promedio ponderado por energía. El sonido sí procesa todas las notas.
- El protector mide picos de muestra, no picos reales (true peak).
