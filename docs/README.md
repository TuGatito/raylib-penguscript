<div align="center">

<img src="assets/logo.png" alt="raylib-penguscript logo" width="120" />

# Documentación de `raylib-penguscript`

Guías completas de las capas seguras y verificación para usar **raylib** y **raygui** desde **PenguScript**.

[← Volver al README principal](../README.md)

</div>

---

## Guías disponibles

| Guía | Módulo | Descripción |
| :--- | :--- | :--- |
| [penguray.md](penguray.md) | `src/penguray.pengu` | Contexto, ownership, guards RAII, recursos 2D/3D, audio, callbacks y límites |
| [pengugui.md](pengugui.md) | `src/pengugui.pengu` | `TextInput`, controles raygui, validación de estilos `.rgs`, tooltips e hilos |
| [pengucam.md](pengucam.md) | `src/pengucam.pengu` | `CameraRig` por valor, modo 3D RAII (`with`) y límites |
| [pengumath.md](pengumath.md) | `src/pengumath.pengu` | Wrappers seguros de valor para las 146 funciones de `raymath` |
| [penguease.md](penguease.md) | `src/penguease.pengu` | Funciones puras de easing compatibles con `reasings.h` |
| [pengulights.md](pengulights.md) | `src/pengulights.pengu` | Estado seguro y reutilizable de luces para shaders estilo `rlights.h` |
| [verificacion.md](verificacion.md) | `scripts/` & `tests/` | Pruebas, contratos de compilación y runtime, auditoría, `bindgen` y solución de problemas |

## Arquitectura de capas

```mermaid
flowchart TD
    App["Tu aplicación PenguScript"]
    subgraph Safe["Capa segura (sin unsafe ni raw&lt;T&gt;)"]
        PR["penguray — recursos, ventana, audio, guards"]
        PG["pengugui — controles, TextInput, estilos"]
        PC["pengucam — CameraRig y modo 3D"]
        PM["pengumath — 146 funciones raymath"]
        PE["penguease — easings puros"]
        PL["pengulights — luces rlights.h"]
    end
    subgraph Raw["Bindings crudos (native/*.d.pengu)"]
        RL["raylib.d / raygui.d / rcamera.d / raymath.d / rlgl.d"]
        Shim["raylib_pengu_extra.c — shim C seguro"]
    end
    Vendor["vendor/ — raylib 6.5-dev & raygui 5.1-dev"]

    App --> Safe
    PG --> PR
    PC --> PR
    PL --> PR
    Safe --> Raw
    Raw --> Vendor
```

> [!TIP]
> Si estás empezando, lee primero [penguray.md](penguray.md) para entender el ciclo de vida de `Window`, `AudioDevice` y `FrameGuard`, y después consulta el módulo que necesites.
