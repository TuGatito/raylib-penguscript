# `raymath_ext`: matemáticas seguras

`src/raymath_ext.pengu` envuelve las 146 funciones de `native/raymath.d.pengu`
como funciones de valor, sin `raw<T>` ni `unsafe` en la API pública.

## Importar

~~~pengu
invoke "../native/raylib.d" as rl
invoke "../src/raymath_ext"
~~~

## Funciones

Los nombres y tipos coinciden con `raymath`: `Clamp`, `Lerp`, `Vector2Add`,
`Vector3Normalize`, `MatrixMultiply`, `QuaternionSlerp`, etc. Reciben y
devuelven `rl::Vector2`, `rl::Vector3`, `rl::Vector4`, `rl::Matrix` o escalares.

~~~pengu
suma = raymath_ext::Vector2Add(
  rl::Vector2(float::from(1.0), float::from(2.0)),
  rl::Vector2(float::from(3.0), float::from(4.0))
)
~~~

## Funciones con parámetros de salida

Las tres funciones que en C reciben punteros se convierten en runes de
resultado:

| Función C | Wrapper seguro | Resultado |
|---|---|---|
| `Vector3OrthoNormalize` | `raymath_ext::Vector3OrthoNormalize(v1, v2)` | `OrthoNormalized` con `first()` y `second()` |
| `QuaternionToAxisAngle` | `raymath_ext::QuaternionToAxisAngle(q)` | `AxisAngle` con `axis()` y `angle()` |
| `MatrixDecompose` | `raymath_ext::MatrixDecompose(mat)` | `MatrixDecomposition` con `translation()`, `rotation()` y `scale()` |

~~~pengu
q = raymath_ext::QuaternionFromAxisAngle(
  rl::Vector3(float::from(0.0), float::from(1.0), float::from(0.0)),
  float::from(90.0)
)
eje_angulo = raymath_ext::QuaternionToAxisAngle(q)
~~~

Los valores no finitos (`NaN`/infinito) siguen las reglas de raymath: las
operaciones matemáticas son puras y el llamador es responsable de no pasar
valores no finitos cuando el resultado deba ser utilizable.
