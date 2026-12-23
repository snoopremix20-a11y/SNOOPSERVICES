# SNOOPSERVICES DRUMS

Procesador VST3 para kick y snare (Windows 64 bits). Cadena en serie, cada módulo con ON/OFF:

1. **EQ** de 6 bandas con espectro: HP/LP (12 y 24 dB/oct), Bell, Shelf y modo dinámico.
2. **Compresor VCA**: Feed-Forward/Feed-Back, knee, HPF o Thrust en sidechain, mezcla paralela.
3. **EQ pasivo** estilo Pultec: boost y atten en graves, boost con bandwidth y atten sel en agudos.
4. **Transient**: Attack, Sustain y Drive.
5. **Clipper**: de suave a duro, Ceiling y oversampling Off/2x/4x.

## Instalar
Actions → **Compilar DRUMS (Windows)** → descarga **SNOOPSERVICES-DRUMS-Windows-VST3**. Copia
`SNOOPSERVICES DRUMS.vst3` a `C:\Program Files\Common Files\VST3\` y en FL Studio usa
Options → Manage plugins → Find installed plugins.

## Uso
- EQ: arrastra un punto (frecuencia y ganancia), rueda del ratón para Q, doble clic activa o apaga.
- Latencia: 0 muestras con oversampling Off; unas pocas con 2x o 4x.
- El Ceiling limita el pico de muestra mientras el clipper está activo (no es un limitador true-peak).

Usa JUCE 8 (AGPLv3 o licencia comercial).
