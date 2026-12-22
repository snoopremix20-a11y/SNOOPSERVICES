# SNOOPSERVICES

Cadena de voz VST3 (Windows 64 bits): AIR EQ → saturador → compresor óptico → expansor estéreo → delay → reverb.

## Compilar en GitHub (sin instalar nada)

1. Crea un repositorio vacío, por ejemplo `SNOOPSERVICES`.
2. En la página del repositorio: **uploading an existing file**, arrastra el contenido de esta carpeta (no el .zip) y confirma.
3. Comprueba que exista `.github/workflows/build.yml`. Si el navegador no subió la carpeta oculta `.github`,
   usa **Add file → Create new file**, escribe ese nombre y pega el contenido del archivo.
4. Pestaña **Actions** → **Compilar VST3 para Windows**. Al terminar en verde, descarga el artefacto
   **SNOOPSERVICES-Windows-VST3** (hay que iniciar sesión en GitHub).

## Instalar en FL Studio

1. Copia la carpeta `SNOOPSERVICES.vst3` completa en `C:\Program Files\Common Files\VST3\`.
2. FL Studio → **Options → Manage plugins → Find installed plugins**.
3. En el canal de voz del Mixer, añade SNOOPSERVICES en un slot.

## Controles

| Sección | Controles |
|---|---|
| AIR EQ | Corte de graves, Mid Air (presencia), High Air (brillo) |
| Saturador | Drive; Entrada ajusta el nivel antes de toda la cadena |
| Compresor | Peak Reduction, Ganancia, Limit. La aguja muestra la reducción |
| Expansor | Amplitud estéreo, sin cambios al sumar a mono |
| Delay | Tiempo sincronizado al tempo (Slap es fijo), Feedback, Mezcla |
| Reverb | Duración, Pre-delay, Tono, Mezcla |

Doble clic en una perilla vuelve a su valor inicial. La ventana se puede redimensionar.
Los presets son puntos de partida: ajusta Peak Reduction según el nivel de tu voz.

## Compilar en tu PC (opcional)

Con Visual Studio 2022 (C++) y CMake:

```
cmake -S . -B build -A x64
cmake --build build --config Release
```

## Licencia

Usa [JUCE](https://juce.com) 8, con licencia AGPLv3 o comercial (hay un plan gratuito con límite de ingresos).
Si vas a vender o distribuir el plugin, revisa las condiciones.
