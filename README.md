# Juliet

Sintetizador wavetable polifónico (VST3, Windows) hecho con JUCE 8, pensado para FL Studio 24.

## Instalar

1. Pestaña **Actions** → último run en verde de *Build Juliet* → artefacto **Juliet-VST3-Windows**.
2. Cierra FL Studio y copia la carpeta `Juliet.vst3` en `C:\Program Files\Common Files\VST3\`.
3. En FL Studio: *Options → Manage plugins → Find installed plugins*.

## Uso

- **Presets:** elige categoría y preset arriba; `<` y `>` pasan al anterior o siguiente. Los tuyos se guardan en `Documentos\Juliet\Presets\<Categoría>\` como `.juliet`.
- **Wavetable:** dibuja cualquiera de los 4 frames de cada oscilador y recórrelos con Morph.
- **Modulación:** 4 ranuras. Elige fuente (Env 2, LFO, Velocity, Mod Wheel), destino y cantidad.
- **Automatización en FL:** clic derecho sobre una perilla abre el menú del host.
- Doble clic en una perilla la devuelve a su valor inicial.

No importa presets ni wavetables de otros sintetizadores.

## Licencia de JUCE

JUCE 8 es de licencia dual (AGPLv3 o comercial). Revisa sus condiciones antes de distribuir Juliet.
