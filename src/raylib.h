#pragma once
// Para IntelliSense: usa la ruta directa (el compilador nunca ve __INTELLISENSE__)
#if defined(__INTELLISENSE__)
  #include <raylib.h>
// Para el compilador: CMake genera raylib_actual.h con la ruta correcta segun MSVC/MinGW
#elif __has_include("raylib_actual.h")
  #include "raylib_actual.h"
#elif __has_include("../build/_deps/raylib-src/src/raylib.h")
  #include "../build/_deps/raylib-src/src/raylib.h"
#elif __has_include("../build-mingw/_deps/raylib-src/src/raylib.h")
  #include "../build-mingw/_deps/raylib-src/src/raylib.h"
#elif __has_include(<raylib.h>)
  #include <raylib.h>
#else
  #error "raylib.h no encontrado. Ejecuta run_release.bat para compilar primero."
#endif
