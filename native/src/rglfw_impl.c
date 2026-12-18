// Compila GLFW embebido en raylib para la plataforma activa.
#if !defined(_GLFW_X11) && !defined(_GLFW_WAYLAND) && !defined(_GLFW_WIN32) && !defined(_GLFW_COCOA)
#if defined(_WIN32)
#define _GLFW_WIN32
#elif defined(__APPLE__)
#define _GLFW_COCOA
#else
#define _GLFW_X11
#endif
#endif
#include "../../vendor/raylib/src/rglfw.c"
