# ALJ Music Vocal Harmonizer - Etapa 1

Estado: código sin compilar ni probar todavía.

## Compilar sin instalar nada (GitHub)
1. Crea un repositorio en github.com y sube el CONTENIDO de la carpeta ALJMusic
   (con CMakeLists.txt en la raíz). Comprueba que se subió .github/workflows/build.yml.
2. Pestaña Actions > Compilar VST3 > Run workflow.
3. Al terminar, descarga el artefacto ALJ-VST3-Windows.

## Compilar en tu PC
Instala Visual Studio 2022 (carga "Desarrollo para escritorio con C++"), CMake y Git. Luego:

    cmake -B build
    cmake --build build --config Release

## Instalar en Ableton Live 12
Copia la carpeta "ALJ Music Vocal Harmonizer.vst3" en C:\Program Files\Common Files\VST3.
En Live: Settings > Plug-Ins > activa VST3 system folders > Rescan.

## Funciona en esta etapa
- Interfaz escalable, parámetros automatizables y guardado con el proyecto.
- Input Gain, volumen/pan/mute/solo de la Voz Principal, Activar (bypass).
- Forma de onda de entrada, medidor de voz principal, restaurar valores.

## Todavía NO procesa audio
Armonías, detección de tonalidad y sus controles (Etapa 3); efectos (Etapa 4);
canales Armonías y Coros Extra (Etapa 3); banco y guardado de presets (Etapa 2).
Los botones de presets y Detectar aparecen deshabilitados.
El botón de ajustes, minimizar y cerrar de la imagen se omiten: Ableton pone los de la ventana.

JUCE tiene su propia licencia: revisa sus condiciones antes de vender el plugin.
