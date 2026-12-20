<div align="center">

[← Documentación](README.md) · [README principal](../README.md) · [pengumath →](pengumath.md)

</div>

# `pengucam`: cámara 3D segura

> **Módulo:** `src/pengucam.pengu` · **Tipo principal:** `CameraRig` · **Requiere `unsafe`:** No

`src/pengucam.pengu` envuelve las operaciones de cámara en un rune por
valor, `CameraRig`. Las operaciones que en `native/rcamera.d.pengu` reciben
`raw<Camera3D>` se delegan al shim C con funciones que toman y devuelven
`Camera3D` por valor, de modo que la capa de PenguScript no crea punteros ni
expone `raw()`/`unsafe` en su API pública. `CameraRig` es un valor puro:
copiarlo duplica sus campos sin estado compartido. El checker actual trata
conservadoramente los runes importados de los bindings como no `Send`, por lo
que `CameraRig` no cruza hilos; úsalo en el hilo que lo crea.

## Contenido

- [Crear una cámara](#crear-una-cámara)
- [Copias](#copias)
- [Consultas](#consultas)
- [Mutadores](#mutadores)
- [Dibujar en modo 3D](#dibujar-en-modo-3d)
- [Ejemplo](#ejemplo)
- [Por qué `CameraRig` y no `Camera`](#por-qué-camerarig-y-no-camera)
- [Límites conocidos](#límites-conocidos)

---

## Crear una cámara

```pengu
mut camara = pengucam::camera(
  rl::Vector3(float::from(3.0), float::from(2.0), float::from(3.0)),
  rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0)),
  rl::Vector3(float::from(0.0), float::from(1.0), float::from(0.0)),
  float::from(45.0),
  0
)
```

`fovy` debe ser finito y positivo; `proyeccion` solo admite `0` (perspectiva)
o `1` (ortográfica). `set_fovy` y `projection_matrix` también rechazan valores
no finitos. `camera_look_at(posicion, objetivo)` usa `up = (0, 1, 0)`,
`fovy = 45` y proyección perspectiva.

Los campos de `CameraRig`/`camera` son opcionales con valores por defecto:
`position = (0, 0, 0)`, `target = (0, 0, -1)`, `up = (0, 1, 0)`, `fovy = 45`
y `projection = 0`. Así, `pengucam::camera()` crea una cámara perspectiva
válida mirando hacia `-Z` y `pengucam::camera(posicion)` cambia solo la
posición:

```pengu
mut camara = pengucam::camera()
mut otra = pengucam::camera(
  rl::Vector3(float::from(3.0), float::from(2.0), float::from(3.0))
)
```

## Copias

```pengu
mut original = pengucam::camera_look_at(pos, objetivo)
mut copia = original
copia.move_forward(float::from(2.0), true)
// `original` conserva su posición
```

No hay estado compartido ni recurso que liberar. `set_fovy` valida un ángulo
positivo y `set_projection` valida `0`/`1`; `projection_matrix(aspecto)` valida
un aspecto positivo.

## Consultas

| Método | Devuelve |
| :--- | :--- |
| `position()` / `target()` / `up()` | `Vector3` |
| `fovy()` / `projection()` | `float` / `int` |
| `forward()` / `up_vector()` / `right()` | `Vector3` |
| `view_matrix()` | `Matrix` |
| `projection_matrix(aspecto)` | `Matrix` |

## Mutadores

| Método | Efecto |
| :--- | :--- |
| `set_position(v)` | Cambia la posición |
| `set_target(v)` / `look_at(v)` | Cambia el objetivo |
| `set_up(v)` | Cambia el vector arriba |
| `set_fovy(v)` | Cambia el campo de visión |
| `set_projection(p)` | Cambia la proyección |
| `move_forward(distancia, en_plano_mundial)` | Avanza |
| `move_up(distancia)` | Sube |
| `move_right(distancia, en_plano_mundial)` | Se desplaza a la derecha |
| `move_to_target(distancia)` | Se acerca al objetivo |
| `yaw(angulo, alrededor_del_objetivo)` | Gira en horizontal |
| `pitch(angulo, bloquear_vista, alrededor_del_objetivo, rotar_arriba)` | Gira en vertical |
| `roll(angulo)` | Rota la cámara |

> [!NOTE]
> `yaw`, `pitch` y `roll` reciben radianes. Las operaciones de movimiento no
> validan ángulos: son transformaciones numéricas seguras; los valores no
> finitos (`NaN`/infinito) son responsabilidad del llamador como en raymath.

## Dibujar en modo 3D

No hay `begin_mode()`/`end_mode()` manuales. `with` recibe `ref<FrameGuard>`
(garantiza un frame activo) y un callback que también recibe
`ref<FrameGuard>`; una guarda local llama a `EndMode3D` aunque el callback
termine por un pánico. Si no hay un frame activo o ya hay otro modo 3D abierto,
`with` falla con un pánico antes de llamar a raylib:

```pengu
dibujar = (m: ref<penguray::FrameGuard>) -> void
  modelo.draw(m, rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0)), float::from(1.0), rl::WHITE)
  m.draw_grid(20, float::from(1.0))

marco = ventana.begin_frame()
camara.with(ref(marco), dibujar)
```

## Ejemplo

```pengu
invoke "std/io"
invoke "../native/raylib.d" as rl
invoke "../src/penguray"
invoke "../src/pengucam"

main = -> void
  ventana = penguray::Window(640, 360, "pengucam")
  modelo = penguray::model_from_cube(
    ventana, float::from(1.0), float::from(1.0), float::from(1.0)
  )
  mut camara = pengucam::camera_look_at(
    rl::Vector3(float::from(3.0), float::from(2.0), float::from(3.0)),
    rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0))
  )

  dibujar = (m: ref<penguray::FrameGuard>) -> void
    modelo.draw(m, rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0)), float::from(1.0), rl::WHITE)
    m.draw_grid(20, float::from(1.0))

  while not ventana.should_close()
    camara.yaw(float::from(0.01), true)
    marco = ventana.begin_frame()
    marco.clear_background(rl::RAYWHITE)
    camara.with(ref(marco), dibujar)
```

`CameraRig` también ofrece `mut orbit(angulo)`, que rota la posición de la
cámara alrededor de su objetivo en el eje Y con la misma idea que
`UpdateCamera(..., CAMERA_ORBITAL)`.

## Por qué `CameraRig` y no `Camera`

> [!IMPORTANT]
> Raylib define `echo Camera = Camera3D`. El compilador de PenguScript reduce los
> tipos importados cualificados a su nombre simple, así que un rune local llamado
> `Camera` se confundiría con `raylib::Camera` y los métodos de la cámara
> acabarían llamándose sobre el tipo crudo. `CameraRig` evita la colisión sin
> renunciar a la semántica de valor.

## Límites conocidos

- No envuelve otras cámaras de raylib (`Camera2D`) ni utilidades de `raymath`.
- `projection` sigue siendo un `int`; para usar el enum necesitas un cast dentro
  de `unsafe` al llamar a la API cruda.
- Las operaciones envueltas viven en el shim C con punteros internos; no hay
  `raw()` público. Para funciones de cámara no envueltas se usa
  `native/rcamera.d` dentro de `unsafe`.
- `CameraRig` no implementa `Send` en el checker actual porque contiene el rune
  importado `rl::Camera3D`; es una restricción conservadora, no una limitación
  de funcionalidad en el hilo principal.

---

<div align="center">

[← pengugui](pengugui.md) · [Índice de docs](README.md) · [pengumath →](pengumath.md)

</div>
