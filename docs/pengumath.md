<div align="center">

[← Documentación](README.md) · [README principal](../README.md) · [penguease →](penguease.md)

</div>

# `pengumath`: matemáticas seguras

> **Módulo:** `src/pengumath.pengu` · **Cobertura:** 146/146 funciones de `raymath` · **Requiere `unsafe`:** No

`src/pengumath.pengu` envuelve las 146 funciones de `native/raymath.d.pengu`
como funciones de valor, sin `raw<T>` ni `unsafe` en la API pública.

---

## Importar

```pengu
invoke "../native/raylib.d" as rl
invoke "../src/pengumath"
```

## Funciones

Los nombres y tipos coinciden con `raymath`: `Clamp`, `Lerp`, `Vector2Add`,
`Vector3Normalize`, `MatrixMultiply`, `QuaternionSlerp`, etc. Reciben y
devuelven `rl::Vector2`, `rl::Vector3`, `rl::Vector4`, `rl::Matrix` o escalares.

```pengu
suma = pengumath::Vector2Add(
  rl::Vector2(float::from(1.0), float::from(2.0)),
  rl::Vector2(float::from(3.0), float::from(4.0))
)
```

Fábricas de conveniencia con todos los componentes opcionales a `0`:
`pengumath::vector2(x, y)`, `pengumath::vector3(x, y, z)` y
`pengumath::vector4(x, y, z, w)`.

```pengu
cero = pengumath::vector3()
punto = pengumath::vector2(float::from(4.0), float::from(2.5))
```

## Funciones con parámetros de salida

Las tres funciones que en C reciben punteros se convierten en runes de
resultado:

| Función C | Wrapper seguro | Resultado |
| :--- | :--- | :--- |
| `Vector3OrthoNormalize` | `pengumath::Vector3OrthoNormalize(v1, v2)` | `OrthoNormalized` con `first()` y `second()` |
| `QuaternionToAxisAngle` | `pengumath::QuaternionToAxisAngle(q)` | `AxisAngle` con `axis()` y `angle()` |
| `MatrixDecompose` | `pengumath::MatrixDecompose(mat)` | `MatrixDecomposition` con `translation()`, `rotation()` y `scale()` |

```pengu
q = pengumath::QuaternionFromAxisAngle(
  rl::Vector3(float::from(0.0), float::from(1.0), float::from(0.0)),
  float::from(90.0)
)
eje_angulo = pengumath::QuaternionToAxisAngle(q)
```

> [!NOTE]
> Los valores no finitos (`NaN`/infinito) siguen las reglas de raymath: las
> operaciones matemáticas son puras y el llamador es responsable de no pasar
> valores no finitos cuando el resultado deba ser utilizable.

---

<div align="center">

[← pengucam](pengucam.md) · [Índice de docs](README.md) · [penguease →](penguease.md)

</div>
