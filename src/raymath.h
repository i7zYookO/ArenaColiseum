#pragma once
#if defined(__INTELLISENSE__)
  #include <raymath.h>
#elif __has_include("raymath_actual.h")
  #include "raymath_actual.h"
#elif __has_include("../build/_deps/raylib-src/src/raymath.h")
  #include "../build/_deps/raylib-src/src/raymath.h"
#elif __has_include("../build-mingw/_deps/raylib-src/src/raymath.h")
  #include "../build-mingw/_deps/raylib-src/src/raymath.h"
#elif __has_include(<raymath.h>)
  #include <raymath.h>
#else
  #error "raymath.h no encontrado. Ejecuta run_release.bat para compilar primero."
#endif
