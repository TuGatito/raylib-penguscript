# `rcamera_ext`: cámara 3D segura

`src/rcamera_ext.pengu` envuelve las doce funciones de `native/rcamera.d.pengu`
en un rune por valor, `CameraRig`. La API cruda exige `raw<Camera3D>` y
`unsafe`; la capa extendida oculta esa creación de punteros y conserva la
semántica de copia de un `Camera3D`.

## Importar

~~~pengu
invoke "../native/raylib.d" as rl
invoke "../src/rcamera_ext"
~~~

## Crear una cámara

~~~pengu
mut camara = rcamera_ext::camera(
  rl::Vector3(float::from(3.0), float::from(2.0), float::from(3.0)),
  rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0)),
  rl::Vector3(float::from(0.0), float::from(1.0), float::from(0.0)),
  float::from(45.0),
  0
)
~~~

`camera(posicion, objetivo, arriba, fovy, proyeccion)` es el constructor con
todos los campos. `proyeccion` es el entero de `CameraProjection` (`0` =
perspectiva, `1` = ortográfica).

Atajo:

~~~pengu
camara = rcamera_ext::camera_look_at(
  rl::Vector3(float::from(3.0), float::from(2.0), float::from(3.0)),
  rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0))
)
~~~

`camera_look_at` usa `up = (0, 1, 0)`, `fovy = 45` y proyección perspectiva.

## Copias

`CameraRig` es un valor: copiarlo duplica sus campos. Mover una copia no cambia
la original, algo útil para previsualizar movimientos:

~~~pengu
mut original = rcamera_ext::camera_look_at(pos, objetivo)
mut copia = original
copia.move_forward(float::from(2.0), true)
-- `original` conserva su posición
~~~

No hay estado compartido ni recurso que liberar.

## Consultas

| Método | Devuelve |
|--------|----------|
| `raw()` | `raylib::Camera3D` |
| `position()` / `target()` / `up()` | `Vector3` |
| `fovy()` | `float` |
| `projection()` | `int` |
| `forward()` / `up_vector()` / `right()` | `Vector3` |
| `view_matrix()` | `Matrix` |
| `projection_matrix(aspecto)` | `Matrix` |

## Mutadores

Los métodos `mut` se llaman sobre una variable `mut`:

| Método | Efecto |
|--------|--------|
| `set_position(v)` | Cambia la posición |
| `set_target(v)` | Cambia el objetivo |
| `look_at(v)` | Apunta al objetivo |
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

`yaw`, `pitch` y `roll` reciben radianes.

## Dibujar en modo 3D

`begin_mode()` y `end_mode()` equivalen a `BeginMode3D`/`EndMode3D`. Para
garantizar el cierre, usa `with`:

~~~pengu
dibujar = () -> void
  raylib_ext::draw_grid(20, float::from(1.0))
  modelo.draw(rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0)), float::from(1.0), rl::WHITE)

camara.with(dibujar)
~~~

`with` recibe `function<() -> void>`, llama a `BeginMode3D`, ejecuta el bloque y
llama a `EndMode3D`.

## Ejemplo

~~~pengu
invoke "../native/raylib.d" as rl
invoke "../src/raylib_ext"
invoke "../src/rcamera_ext"

main = -> void
  ventana = raylib_ext::Window(640, 360, "rcamera_ext")
  modelo = raylib_ext::model_from_mesh(raylib_ext::gen_mesh_cube(
    float::from(1.0), float::from(1.0), float::from(1.0)
  ))
  mut camara = rcamera_ext::camera_look_at(
    rl::Vector3(float::from(3.0), float::from(2.0), float::from(3.0)),
    rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0))
  )

  dibujar = () -> void
    raylib_ext::draw_grid(20, float::from(1.0))
    modelo.draw(
      rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0)),
      float::from(1.0),
      rl::WHITE
    )

  while not ventana.should_close()
    camara.yaw(float::from(0.01), true)
    ventana.begin_drawing()
    ventana.clear_background(rl::RAYWHITE)
    camara.with(dibujar)
    ventana.end_drawing()
~~~

## Por qué `CameraRig` y no `Camera`

Raylib define `echo Camera = Camera3D`. El compilador de PenguScript reduce los
tipos importados cualificados a su nombre simple, así que un rune local llamado
`Camera` se confundiría con `raylib::Camera` y los métodos de la cámara
acabarían llamándose sobre el tipo crudo. `CameraRig` evita la colisión sin
renunciar a la semántica de valor.

## Límites conocidos

- No envuelve otras cámaras de raylib (`Camera2D`) ni utilidades de `raymath`.
- `projection` sigue siendo un `int`; para usar el enum necesitas un cast en
  `unsafe`.
- La creación del `raw<Camera3D>` para las llamadas crudas queda encapsulada,
  pero `raw()` sigue disponible como escape hatch.
