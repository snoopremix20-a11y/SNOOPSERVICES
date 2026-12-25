# SNOOPSERVICES MASTER

Cadena de mastering VST3 (Windows 64 bits). Módulos en serie, cada uno con ON/OFF, y bypass general:

1. **Balance**: ganancia -24 a +12 dB, balance, picos y LUFS (momentary, short, integrado) medidos a la salida.
2. **Saturador**: Tape, Tube, Warm, American; Drive, Mix y compensación (siempre a 2x).
3. **EQ Mid/Side**: 90 Hz, 300 Hz, 3,5 kHz y 11 kHz, de -3 a +4 dB. Candado de graves en Side y auriculares para escuchar solo Mid o Side.
4. **Baxandall**: shelving de graves y agudos, ±4 dB, más Low Cut y Hi Cut (12 dB/oct).
5. **Stereo Width**: ancho 0-200 %, Safe Bass y correlación.
6. **Clipper**: Drive, Ceiling, Soft/Hard, Off/2x/4x y fader de salida.

Latencia: unas pocas muestras (constante al activar o desactivar módulos; solo cambia con el oversampling).
El Ceiling controla el pico de muestra con el clipper activo; no es un limitador true-peak.

## Instalar
Actions → **Compilar MASTER (Windows)** → descarga **SNOOPSERVICES-MASTER-Windows-VST3** y copia
`SNOOPSERVICES MASTER.vst3` a `C:\Program Files\Common Files\VST3\`.

Usa JUCE 8 (AGPLv3 o licencia comercial).
