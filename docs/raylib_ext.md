# `raylib_ext`: recursos con ciclo de vida

`src/raylib_ext.pengu` es una capa experimental y aditiva sobre
`native/raylib.d.pengu`. Envuelve los recursos que raylib obliga a liberar con
`Unload*`, para que el último wrapper vivo se encargue de hacerlo.

No sustituye a los bindings crudos. Cada wrapper expone `.raw()` como préstamo
del handle nativo; la API pública de esta capa no exige `unsafe` ni acepta
`raw<T>` en sus parámetros. Los datos binarios se pasan como `string` y su
longitud se deriva automáticamente. Las funciones `raylib::*` que no tengan
método propio se pueden llamar dentro de `unsafe` desde el consumidor.

## Importar

~~~pengu
invoke "../native/raylib.d" as rl
invoke "../src/raylib_ext"
~~~

El alias `rl` evita escribir `raylib::` en cada tipo. Los ejemplos del
repositorio usan rutas relativas porque viven dentro de él; en un proyecto
externo se ajusta la ruta al paquete.

## Ciclo de vida y copias

Cada recurso tiene un `*State` interno con el `handle` de raylib y un
`destructor`. El wrapper guarda `shared<State>`:

- Copiar un wrapper comparte el mismo recurso.
- El recurso se libera cuando muere la última copia.
- Mover un wrapper no cambia el recurso.
- El orden de destrucción es el inverso al de declaración.

Declara primero los recursos globales (`Window`, `AudioDevice`) y después los
recursos que dependen de ellos:

~~~pengu
ventana = raylib_ext::Window(800, 450, "orden")
audio = raylib_ext::AudioDevice()
textura = raylib_ext::load_texture("imagen.png")
~~~

Al terminar `main`, `textura` se libera antes que `audio`, y `audio` antes que
`ventana`.

## Ventana

| Método | Descripción |
|--------|-------------|
| `is_ready() -> bool` | La ventana está inicializada |
| `should_close() -> bool` | El usuario pidió cerrar |
| `set_target_fps(fps)` | FPS objetivo |
| `begin_drawing()` / `end_drawing()` | Delimitan el frame |
| `clear_background(color)` | Limpia el framebuffer |
| `take_screenshot(ruta)` | Guarda una captura |

El constructor es `Window(ancho, alto, titulo)`. El destructor llama a
`CloseWindow`.

## Imágenes y texturas

`ImageHandle` es una imagen en RAM; `TextureHandle` es una textura en GPU.
`ImageHandle.to_texture()` sube la imagen y devuelve una textura independiente.

### `ImageHandle`

Métodos: `raw`, `is_valid`, `width`, `height`, `format`, `duplicate`,
`to_texture`, `save(ruta) -> bool`, `save_as_code(ruta) -> bool`.

Factories:

| Factory | Equivalente crudo |
|---------|-------------------|
| `load_image(ruta)` | `LoadImage` |
| `image_from_texture(textura)` | `LoadImageFromTexture` |
| `image_from_screen()` | `LoadImageFromScreen` |
| `gen_image_color(ancho, alto, color)` | `GenImageColor` |
| `gen_image_checked(ancho, alto, checks_x, checks_y, a, b)` | `GenImageChecked` |
| `gen_image_white_noise(ancho, alto, factor)` | `GenImageWhiteNoise` |
| `gen_image_perlin_noise(ancho, alto, ox, oy, escala)` | `GenImagePerlinNoise` |
| `gen_image_cellular(ancho, alto, tamano_celda)` | `GenImageCellular` |
| `gen_image_text(ancho, alto, texto)` | `GenImageText` |

### `TextureHandle`

Métodos: `raw`, `is_valid`, `id`, `width`, `height`, `format`, `draw`,
`draw_v`, `draw_ex`, `draw_rec`, `draw_pro`.

Factories: `load_texture(ruta)` y `texture_from_image(imagen)`.

~~~pengu
imagen = raylib_ext::gen_image_checked(64, 64, 8, 8, rl::SKYBLUE, rl::DARKBLUE)
textura = imagen.to_texture()
textura.draw(20, 20)
~~~

## Render textures

`RenderTextureHandle` encapsula el framebuffer, su textura de color y su
profundidad. Se libera con `UnloadRenderTexture`.

Métodos: `raw`, `texture_raw`, `is_valid`, `width`, `height`, `begin`, `end`,
`with`, `draw`.

`with` recibe un bloque y garantiza `EndTextureMode`:

~~~pengu
render = raylib_ext::render_texture(320, 180)

dibujar = () -> void
  raylib_ext::clear_background(rl::DARKBLUE)
  textura.draw(20, 20)
  raylib_ext::draw_text("render texture", 20, 140, 20, rl::RAYWHITE)

render.with(dibujar)
render.draw(40, 410)
~~~

`draw` usa la orientación correcta de raylib (la textura de un framebuffer
está invertida en Y).

Factories: `render_texture(ancho, alto)` y
`render_texture_ex(ancho, alto, formato)`.

## Fuentes

`FontHandle` puede ser propietario o una vista de la fuente por defecto.

Métodos: `raw`, `is_valid`, `base_size`, `glyph_count`,
`measure(texto, tamano, espaciado) -> Vector2`,
`draw(texto, posicion, tamano, espaciado, tint)`.

Factories: `default_font()`, `load_font(ruta, tamano)`,
`load_font_ex(ruta, tamano, caracteres)` (donde `caracteres` es un string UTF-8
con los caracteres a incluir; vacío usa el juego por defecto) y
`font_from_image(imagen, clave, primer_caracter)`.

`default_font()` no descarga la fuente: su estado interno tiene `owned = false`.
El resto de fuentes se descargan con `UnloadFont`.

## Shaders

`ShaderHandle` libera el programa con `UnloadShader` cuando es válido.

Métodos: `raw`, `is_valid`, `id`, `location(nombre)`,
`location_attrib(nombre)`. Factories: `load_shader(vs, fs)` y
`shader_from_memory(codigo_vs, codigo_fs)`.

No hay wrapper para el shader por defecto de raylib; usa `rl::*` o el shader
que cargues explícitamente.

## Modelos

`ModelHandle` es dueño del modelo, sus mallas y sus materiales. No envuelvas
por separado una malla que hayas pasado a `model_from_mesh`: el modelo la
liberará.

Métodos: `raw`, `is_valid`, `mesh_count`, `material_count`, `draw`,
`draw_ex`, `draw_wires`, `draw_wires_ex`.

Factories: `load_model(ruta)` y `model_from_mesh(malla)`.

~~~pengu
modelo = raylib_ext::model_from_mesh(raylib_ext::gen_mesh_cube(
  float::from(1.0), float::from(1.0), float::from(1.0)
))
modelo.draw(
  rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0)),
  float::from(1.0),
  rl::SKYBLUE
)
~~~

Los literales de `float` necesitan `float::from(...)` cuando el parámetro es
`float`; por eso los ejemplos escriben `float::from(1.0)`.

## Audio

Declara `AudioDevice` antes de crear sonidos, músicas o streams, y mantenlo vivo
hasta que mueran.

`AudioDevice`: `is_ready()`, `set_master_volume(volumen)`.

`SoundHandle`: `raw`, `is_valid`, `play`, `stop`, `pause`, `resume`,
`is_playing`, `set_volume`, `set_pitch`, `set_pan`. Factories:
`load_sound(ruta)` y `sound_from_wave(onda)`. La onda no se transfiere.

`WaveHandle`: `raw`, `is_valid`, `frame_count`, `sample_rate`, `channels`,
`to_sound`, `save(ruta)`. Factories: `load_wave(ruta)` y
`wave_from_memory(tipo, datos)`.

`MusicHandle`: `raw`, `is_valid`, `play`, `update`, `stop`, `pause`, `resume`,
`is_playing`, `seek`, `set_volume`, `set_pitch`, `set_pan`, `time_length`,
`time_played`. `update` debe llamarse una vez por frame mientras suena.
Factories: `load_music(ruta)` y `music_from_memory(tipo, datos)`.

`AudioStreamHandle`: `raw`, `is_valid`, `play`, `pause`, `resume`, `stop`,
`is_playing`, `is_processed`, `set_volume`, `set_pitch`, `set_pan`,
`update(datos, frames)`. Factory:
`load_audio_stream(sample_rate, sample_size, canales)`.

## Atajos de dibujo

Para no obligar al consumidor a abrir bloques `unsafe`, la capa ofrece
`clear_background(color)`, `draw_text(texto, x, y, tamano, color)`,
`draw_text_ex(fuente, texto, posicion, tamano, espaciado, color)`,
`draw_grid(divisiones, espaciado)`, `gen_mesh_cube(ancho, alto, fondo)`,
`begin_shader_mode(shader)` y `end_shader_mode()`.

## Ejemplo mínimo

~~~pengu
invoke "../native/raylib.d" as rl
invoke "../src/raylib_ext"

main = -> void
  ventana = raylib_ext::Window(640, 360, "raylib_ext")
  imagen = raylib_ext::gen_image_checked(
    64, 64, 8, 8, rl::SKYBLUE, rl::DARKBLUE
  )
  textura = imagen.to_texture()

  while not ventana.should_close()
    ventana.begin_drawing()
    ventana.clear_background(rl::RAYWHITE)
    textura.draw(20, 20)
    ventana.end_drawing()
~~~

## Límites conocidos

- No hay `MaterialHandle` ni `MeshHandle`. `ModelHandle` cubre el caso normal;
  para mallas sueltas usa `raylib::*` y libera a mano.
- Los nombres `TextureHandle`, `FontHandle`, etc. son provisionales. El
  compilador reduce los tipos importados cualificados a su nombre simple, así
  que un wrapper local llamado `Texture` chocaría con `raylib::Texture`.
- La capa no envuelve las 620 funciones de raylib: solo recursos y las
  operaciones más habituales. `.raw()` es la salida para el resto.
