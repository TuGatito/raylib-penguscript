// Compila rtextures.c vendorizado con la plataforma deducida por preprocesador.
// Las capas [native.<os>] pueden adelantar los defines; si no, se deduce el host.
#if !defined(PLATFORM_ANDROID) && !defined(PLATFORM_WEB) && !defined(PLATFORM_WEB_EMSCRIPTEN) && !defined(PLATFORM_DRM) && !defined(PLATFORM_DESKTOP) && !defined(PLATFORM_DESKTOP_GLFW)
#define PLATFORM_DESKTOP
#endif
#if !defined(PLATFORM_ANDROID) && !defined(PLATFORM_WEB) && !defined(PLATFORM_WEB_EMSCRIPTEN) && !defined(PLATFORM_DRM)
#if !defined(_GLFW_X11) && !defined(_GLFW_WAYLAND) && !defined(_GLFW_WIN32) && !defined(_GLFW_COCOA)
#if defined(_WIN32)
#define _GLFW_WIN32
#elif defined(__APPLE__)
#define _GLFW_COCOA
#else
#define _GLFW_X11
#endif
#endif
#endif
#include  "../../vendor/raylib/src/rtextures.c"
