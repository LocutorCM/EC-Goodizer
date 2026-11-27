# EC Goodizer — EC Audio

Plugin de realce dinámico multibanda de un solo control, con interfaz azul inspirada en el flujo de trabajo de Soundgoodizer.

## Características
- Cuatro perfiles seleccionables: A, B, C y D.
- Una sola perilla **Amount** de 0 a 100 %.
- Aro luminoso azul que crece según el valor de Amount.
- Procesamiento de audio propio con división LOW / MID / HIGH, control dinámico y saturación armónica suave.
- Formatos AU y VST3 para macOS.
- Parámetros guardables y automatizables desde el DAW.

## Requisitos
- macOS
- Xcode Command Line Tools
- CMake 3.22+
- Internet en la primera compilación para descargar JUCE 8.0.6.

## Compilar
```bash
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Los plugins compilados estarán en `build/ECGoodizer_artefacts/Release/`.

## Importante
EC Goodizer es un procesador original inspirado en el concepto de realce de un solo control. No utiliza código, presets ni recursos propietarios de Image-Line.
