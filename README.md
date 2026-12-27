# Juliet

Sintetizador wavetable polifónico (VST3, Windows) hecho con JUCE 8, pensado para FL Studio 24.

## Descargar el plugin

1. Pestaña **Actions** → último run en verde de *Build Juliet*.
2. Descarga el artefacto **Juliet-VST3-Windows** (hay que tener sesión iniciada en GitHub).
3. Descomprime y copia la carpeta `Juliet.vst3` en `C:\Program Files\Common Files\VST3\`.
4. En FL Studio: *Options → Manage plugins → Find installed plugins*.

## Compilar en local

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --parallel

## Hoja de ruta

- [x] Fase 1: motor de 16 voces, 2 osciladores wavetable, ADSR, CI
- [ ] Fase 2: filtro multimodo, sub, ruido, unison/detune, pan, FM, 2.ª envolvente, LFOs y matriz
- [ ] Fase 3: distorsión, chorus, delay, reverb
- [ ] Fase 4: presets por categorías
- [ ] Fase 5: interfaz completa

## Licencia de JUCE

JUCE 8 es de licencia dual (AGPLv3 o comercial). Revisa sus condiciones antes de distribuir Juliet.
