<div align="center">

[← Documentación](README.md) · [README principal](../README.md) · [pengugui →](pengugui.md)

</div>

# `penguease`: funciones de easing compatibles con `reasings.h`

> **Módulo:** `src/penguease.pengu` · **Requiere `Window`:** No · **Requiere `unsafe`:** No

`src/penguease.pengu` expone las funciones `Ease*(t, b, c, d) -> float` con la
misma firma y fórmulas que `reasings.h`, más `NoEase`. Son funciones puras y
seguras: no requieren ventana, frame ni `unsafe`.

---

## Importar

```pengu
invoke "std/float"
invoke "../src/penguease"
invoke "../native/raylib.d" as rl
invoke "../src/penguray"
```

## Uso

```pengu
t = float::from(0.5)
b = float::from(0.0)
c = float::from(200.0)
d = float::from(1.0)

pos_x = penguease::EaseSineOut(t, b, c, d)
pos_y = penguease::EaseBounceOut(t, b, c, d)
```

## Funciones disponibles

| Familia | Funciones |
| :--- | :--- |
| **Lineal** | `EaseLinearNone`, `EaseLinearIn`, `EaseLinearOut`, `EaseLinearInOut` |
| **Sine** | `EaseSineIn`, `EaseSineOut`, `EaseSineInOut` |
| **Circ** | `EaseCircIn`, `EaseCircOut`, `EaseCircInOut` |
| **Cubic** | `EaseCubicIn`, `EaseCubicOut`, `EaseCubicInOut` |
| **Quad** | `EaseQuadIn`, `EaseQuadOut`, `EaseQuadInOut` |
| **Expo** | `EaseExpoIn`, `EaseExpoOut`, `EaseExpoInOut` |
| **Back** | `EaseBackIn`, `EaseBackOut`, `EaseBackInOut` |
| **Bounce** | `EaseBounceOut`, `EaseBounceIn`, `EaseBounceInOut` |
| **Elastic** | `EaseElasticIn`, `EaseElasticOut`, `EaseElasticInOut` |
| **Sin easing** | `NoEase(t, b, c, d)` devuelve `b` |

> [!NOTE]
> `tests/headless.pengu` prueba valores representativos de varias funciones.

---

<div align="center">

[← pengumath](pengumath.md) · [Índice de docs](README.md) · [pengulights →](pengulights.md)

</div>
