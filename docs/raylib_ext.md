# `raylib_ext`: recursos con contexto y guards RAII

`src/raylib_ext.pengu` envuelve los recursos de raylib que requieren
`Unload*`/`Close*`, valida las precondiciones y ata su vida a la ventana o al
dispositivo de audio que los creó. La API pública no expone `raw<T>`, no exige
`unsafe` y no ofrece `.raw()`; para funciones no envueltas se usa la API cruda
de `native/raylib.d` dentro de `unsafe`.

## Importar

~~~pengu
invoke "../native/raylib.d" as rl
invoke "../src/raylib_ext"
~~~

En un proyecto consumidor se usa la ruta instalada:
`invoke "std/raylib_penguscript/native/raylib.d" as rl` y
`invoke "std/raylib_penguscript/src/raylib_ext"`.

## Contexto, ownership e hilos

- `Window(ancho, alto, titulo)` abre la única ventana del proceso. Si ya hay
  una abierta o falla GLFW/OpenGL, la construcción falla con un pánico claro.
  Copiar un `Window` comparte su `WindowState`; el `CloseWindow` se ejecuta
  cuando muere la última copia y ya no quedan recursos que lo retengan.
- `AudioDevice()` abre el único dispositivo de audio del proceso con la misma
  regla de instancia única.
- `load_texture`, `render_texture`, `load_font`, `load_shader`, `load_model`,
  `texture_from_image`, etc. reciben `ventana: Window` (o `deviceo:
  AudioDevice` para sonido/música/streams) y guardan internamente un
  `shared<WindowState>`/`shared<AudioState>`. Por eso un recurso no puede
  sobrevivir a la ventana/dispositivo que lo creó.
- Los handles (`TextureHandle`, `FontHandle`, ...) solo tienen constructor
  privado y campos privados; copiarlos comparte el estado y el último los
  libera. No se pueden forjar desde handles nativos ni crear con constructores
  públicos.
- `Window`, `AudioDevice`, los handles y los guards no son `Send`: las
  operaciones de dibujo/audio están atadas al hilo propietario del contexto
  (OpenGL/raylib usan estado global no concurrente). `CameraRig` es un valor
  puro copiable, pero el checker también lo rechaza conservadoramente al
  contener tipos importados de los bindings.

## Ventana, frames y dibujo

| Miembro | Efecto |
|----------|---------|
| `Window(ancho, alto, titulo)` | Abre la ventana (pánico si falla o ya existe) |
| `is_ready()`, `should_close()` | Estado de la ventana |
| `set_target_fps(fps)` | Valida `fps > 0` |
| `take_screenshot(ruta)` | Guarda una captura; valida ruta no vacía |
| `width()`, `height()`, `fps()` | Consulta tamaño de pantalla y FPS |
| `set_title(titulo)`, `set_size(ancho, alto)`, `set_min_size`, `set_max_size` | Configuración de ventana validada |
| `toggle_fullscreen()`, `set_opacity(opacidad)`, `set_focused()` | Estado de ventana |
| `key_down/pressed/released/up(tecla)` | Entrada de teclado tipada |
| `char_pressed()`, `mouse_x/y/position/delta/wheel` | Entrada de texto y ratón |
| `mouse_button_down/pressed/released/up(boton)` | Botones del ratón |
| `begin_frame() -> FrameGuard` | Empieza un frame; pánico si ya hay otro `FrameGuard` vivo; `EndDrawing` se ejecuta en el destructor |
| `with_frame(dibujar)` | Crea un `FrameGuard` local y llama a `dibujar(ref(marco))` |

`FrameGuard` es un rune no copiable con constructor privado. Sus métodos
`clear_background(color)`, `draw_text(texto, x, y, tamano, color)` y
`draw_grid(divisiones, espaciado)` validan sus argumentos. También expone
dibujo 2D validado: `draw_line`, `draw_line_ex`, `draw_rectangle`,
`draw_rectangle_lines`, `draw_rectangle_rounded`, `draw_circle`,
`draw_circle_lines`, `draw_triangle` y `draw_poly`. Los métodos de dibujo de
los recursos y de raygui reciben `ref<FrameGuard>` para garantizar que hay un
frame activo en ese hilo. El shim C comprueba además que el frame está activo
y mantiene flags atómicos de cada modo para que los guards no se puedan anidar
ni usar con la ventana cerrada.

`RenderTextureHandle.with(ref(marco), dibujar)`, `CameraRig.with(...)`,
`raylib_ext::with_shader(...)` y `raylib_ext::with_font(...)` usan guardas
locales RAII: llaman a `EndTextureMode`, `EndMode3D`, `EndShaderMode` o
restauran la fuente por defecto aunque el callback salga por un pánico. No se
pueden anidar dos guards del mismo tipo: el segundo intento falla antes de
llamar a raylib. Mientras `with_font` está activo no se puede cargar ni
restablecer un estilo de raygui (`raygui_ext::load_style*` lanza un pánico),
porque raygui descargaría la textura de la fuente prestada.

## Imágenes

`ImageHandle` es memoria CPU; no necesita `Window` para crearse o destruirse.
Métodos: `is_valid`, `width`, `height`, `format`, `duplicate`,
`save(ruta) -> bool`, `save_as_code(ruta) -> bool`. No tiene `.raw()`.

Fábricas: `load_image(ruta)`, `image_from_memory(tipo, datos: string)`,
`image_from_texture(ventana, textura)`, `image_from_screen(ventana)`,
`gen_image_color`, `gen_image_checked`, `gen_image_white_noise`,
`gen_image_perlin_noise`, `gen_image_cellular`, `gen_image_text`.

Las dimensiones deben estar entre `1` y `16384`; en `gen_image_checked`,
`checks_x`/`checks_y > 0`; en `gen_image_white_noise`, `factor` en `0..1`; en
`gen_image_perlin_noise`, `escala > 0`; en `gen_image_cellular`,
`tamano_celda > 0`. Los datos de imagen en memoria se pasan como `string` y se
valida que no estén vacíos ni excedan `int`.

## Texturas y render textures

`TextureHandle`: `is_valid`, `id`, `width`, `height`, `format`, `draw`,
`draw_v`, `draw_ex`, `draw_rec`, `draw_pro` (todos los de dibujo reciben
`ref<FrameGuard>`). Fábricas: `texture_from_image(ventana, imagen)` y
`load_texture(ventana, ruta)`.

`RenderTextureHandle`: `is_valid`, `width`, `height`,
`with(ref<marco>, dibujar)`, `draw(ref<marco>, x, y, tint)`.
Fábricas: `render_texture(ventana, ancho, alto)` y
`render_texture_ex(ventana, ancho, alto, formato)` con dimensiones `1..16384` y
`PixelFormat` `1..25`.

~~~pengu
render = raylib_ext::render_texture(ventana, 320, 180)
dibujar = (m: ref<raylib_ext::FrameGuard>) -> void
  m.clear_background(rl::DARKBLUE)
  textura.draw(m, 20, 20)
raylib_ext::with_frame((m: ref<raylib_ext::FrameGuard>) -> void
  render.with(m, dibujar)
  render.draw(m, 40, 410))
~~~

## Fuentes y shaders

`FontHandle`: `is_valid`, `base_size`, `glyph_count`,
`measure(texto, tamano, espaciado)`, `draw(ref<marco>, texto, posicion,
tamano, espaciado, tint)`. Fábricas: `default_font(ventana)`,
`load_font(ventana, ruta, tamano)`, `load_font_ex(ventana, ruta, tamano,
caracteres: string)` (UTF-8; vacío = juego por defecto), `font_from_image`
(requiere `primer_caracter >= 0`). `load_font_ex` pasa la longitud explícita
al shim C, que valida UTF-8 estricto y devuelve una fuente inválida ante
secuencias malformadas. La fuente por defecto tiene `owned = false` y nunca se
descarga.

`with_font(ref<marco>, fuente, dibujar)`: instala la fuente en raygui durante
el callback y restaura la fuente GUI anterior al salir (o la fuente por
defecto si no había una personalizada); el `FontHandle` permanece vivo durante
la guarda. Cargar o restablecer estilos dentro del callback falla con un pánico
antes de cruzar a raygui.

`ShaderHandle`: `is_valid`, `id`, `location(nombre)`,
`location_attrib(nombre)`, `set_float`, `set_int`, `set_vec2`, `set_vec3`,
`set_vec4`, `set_matrix`, `set_texture` (uniforms tipados con localización
validada). Fábricas: `load_shader(ventana, vs, fs)`,
`shader_from_memory(ventana, codigo_vs, codigo_fs)`. Modo seguro:
`with_shader(ref<marco>, shader, dibujar)` con guarda RAII.

## Modelos

`ModelHandle`: `is_valid`, `mesh_count`, `material_count`, `draw`,
`draw_ex`, `draw_wires`, `draw_wires_ex` (reciben `ref<FrameGuard>`).
Fábricas: `load_model(ventana, ruta)` y
`model_from_cube(ventana, ancho, alto, fondo)`. Esta última genera la malla y
crea el modelo en la misma operación, sin exponer un `Mesh` crudo con
ownership ambiguo; el modelo libera la malla al destruirse.

## Audio

`AudioDevice`: `is_ready()`, `set_master_volume(volumen)` (`0..1`).

- `WaveHandle` (CPU, sin contexto): `is_valid`, `frame_count`, `sample_rate`,
  `channels`, `to_sound(deviceo)`, `save(ruta)`. Fábricas `load_wave(ruta)` y
  `wave_from_memory(tipo, datos: string)`; `datos` no vacío y <= `int`.
- `SoundHandle`: `is_valid`, `play`, `stop`, `pause`, `resume`, `is_playing`,
  `set_volume`/`set_pan` (`0..1`/`-1..1`), `set_pitch` (>0). Fábricas
  `load_sound(deviceo, ruta)`, `sound_from_wave(deviceo, onda)`,
  `WaveHandle.to_sound(deviceo)`.
- `MusicHandle`: `is_valid`, `play`, `update`, `stop`, `pause`, `resume`,
  `is_playing`, `seek` (>=0), `set_volume`/`set_pan`/`set_pitch`,
  `time_length`, `time_played`. Fábricas `load_music(deviceo, ruta)` y
  `music_from_memory(deviceo, tipo, datos: string)`. La versión en memoria
  conserva una copia propia del archivo en C porque los decodificadores de
  raylib retienen punteros al búfer original; el destructor libera la copia y
  descarga la música.
- `AudioStreamHandle`: `is_valid`, `play`, `pause`, `resume`, `stop`,
  `is_playing`, `is_processed`, `set_volume`/`set_pan`/`set_pitch`,
  `update(datos: string, frames: int)`. Fábrica
  `load_audio_stream(deviceo, sample_rate, sample_size, canales)` con tasa
  `1..192000`, `sample_size` en `{8, 16, 32}` y `canales` en `1..8`.
  `update` exige `frames > 0` y que la longitud de `datos` sea exactamente
  `frames * canales * (sample_size / 8)`; el shim C vuelve a validarlo antes
  de copiar.

## Errores, pánicos y parsers nativos

Las precondiciones inválidas fallan con `assert::fail` (pánico con mensaje)
antes de cruzar la frontera C. Los fallos de carga de archivos de raylib
devuelven handles con `is_valid() == false` (los destructores no descargan
recursos inválidos). Las variantes `try_load_image`, `try_load_texture`,
`try_load_font`, `try_load_font_ex`, `try_load_shader`,
`try_shader_from_memory`, `try_load_model`, `try_load_wave`, `try_load_sound`,
`try_load_music` y `try_load_audio_stream` devuelven `Result<T, string>` para
tratar el fallo de forma explícita.

Los métodos de acción sobre handles inválidos fallan con un pánico claro antes
de cruzar la frontera C; `save`/`save_as_code` devuelven `false` si el recurso
no es válido. Las validaciones flotantes rechazan `NaN`/infinito y el tamaño de
fuente está acotado a `1..4096`. Los decodificadores de imágenes/audio/fuentes
y el parser de estilos de raylib/raygui son código nativo de terceros: los
bytes malformados siguen siendo la frontera de confianza no verificada por
PenguScript; los estilos `.rgs` de propiedades sí se validan antes de aplicar
propiedades (ver `docs/raygui_ext.md`).

## Límites

No hay `MaterialHandle`/`MeshHandle` ni wrappers para todas las funciones
avanzadas (uniformes, materiales, configuración previa a `InitWindow`, etc.).
Para eso se usa `native/raylib.d` dentro de `unsafe`; la API segura cubre los
recursos y las operaciones habituales. El paquete está verificado en Linux x64
LP64; el binding generado no promete otras ABI.
