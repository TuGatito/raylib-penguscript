<div align="center">

[← Documentación](README.md) · [README principal](../README.md) · [pengugui →](pengugui.md)

</div>

# `penguray`: recursos con contexto y guards RAII

> **Módulo:** `src/penguray.pengu` · **Requiere `unsafe`:** No · **Modelo:** RAII + contexto único

`src/penguray.pengu` envuelve los recursos de raylib que requieren
`Unload*`/`Close*`, valida las precondiciones y ata su vida a la ventana o al
dispositivo de audio que los creó. La API pública no expone `raw<T>`, no exige
`unsafe` y no ofrece `.raw()`; para funciones no envueltas se usa la API cruda
de `native/raylib.d` dentro de `unsafe`.

## Contenido

- [Importar](#importar)
- [Contexto, ownership e hilos](#contexto-ownership-e-hilos)
- [Ventana, frames y dibujo](#ventana-frames-y-dibujo)
- [Imágenes](#imágenes)
- [Texturas y render textures](#texturas-y-render-textures)
- [Fuentes y shaders](#fuentes-y-shaders)
- [Mallas, materiales y modelos](#mallas-materiales-y-modelos)
- [Callbacks](#callbacks)
  - [Shaders, mallas dinámicas y animaciones](#shaders-mallas-dinámicas-y-animaciones)
- [Audio](#audio)
- [Errores, pánicos y parsers nativos](#errores-pánicos-y-parsers-nativos)
- [Ventana ampliada, guards y dibujo](#ventana-ampliada-guards-y-dibujo)
- [Rendimiento, assets y novedades 0.9](#rendimiento-assets-y-novedades-09)
- [Formas, vértices y mezcla personalizada](#formas-vértices-y-mezcla-personalizada)
- [Texto, fuentes y shaders de texto](#texto-fuentes-y-shaders-de-texto)
- [Shaders, render targets y modelos ampliados](#shaders-render-targets-y-modelos-ampliados)
- [Límites](#límites)

---

## Importar

```pengu
invoke "../native/raylib.d" as rl
invoke "../src/penguray"
```

> [!TIP]
> En un proyecto consumidor se usa la ruta instalada:
> `invoke "raylib_penguscript/native/raylib.d" as rl` y
> `invoke "raylib_penguscript/src/penguray"`.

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
| :--- | :--- |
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
`penguray::with_shader(...)` y `penguray::with_font(...)` usan guardas
locales RAII: llaman a `EndTextureMode`, `EndMode3D`, `EndShaderMode` o
restauran la fuente por defecto aunque el callback salga por un pánico. No se
pueden anidar dos guards del mismo tipo: el segundo intento falla antes de
llamar a raylib. Mientras `with_font` está activo no se puede cargar ni
restablecer un estilo de raygui (`pengugui::load_style*` lanza un pánico),
porque raygui descargaría la textura de la fuente prestada.

## Imágenes

`ImageHandle` es memoria CPU; no necesita `Window` para crearse o destruirse.
Cada handle comparte un estado inmutable en PenguScript con un identificador
opaco; el `struct Image` mutable vive en un registro C con mutex. Las
operaciones `mut` trabajan sobre una copia profunda (`ImageCopy`) y confirman
con `rp_image_commit`: si la validación falla, la imagen original permanece
intacta y los alias (`alias = imagen`) ven el cambio tras confirmar.
`duplicate()` crea una copia profunda independiente.

| Grupo | Operaciones |
| :--- | :--- |
| **Consulta y archivo** | `is_valid`, `width`, `height`, `format`, `duplicate`, `save(ruta) -> bool`, `save_as_code(ruta) -> bool`, `pixel_color(x, y)`, `set_pixel(x, y, color)`. No tiene `.raw()`. |
| **Geometría y formato (`mut`)** | `format_to(formato)` (`1..25`), `to_pot(relleno)`, `crop(recorte)` (recorte finito, positivo y dentro de la imagen), `resize(ancho, alto)`, `resize_nn(ancho, alto)`, `resize_canvas(ancho, alto, offset_x, offset_y, relleno)`, `mipmaps()`, `dither(r, g, b, a)` (`1..8`), `blur(tamano)` (`1..256`). |
| **Transformaciones y color (`mut`)** | `alpha_crop(umbral)`, `alpha_clear(color, umbral)`, `alpha_mask(mascara)` (mismo tamaño), `alpha_premultiply()`, `flip_horizontal()`, `flip_vertical()`, `rotate(grados)` (`0..359`), `rotate_cw()`, `rotate_ccw()`, `tint(color)`, `invert()`, `grayscale()`, `contrast(valor)` (`-255..255`), `brightness(valor)` (`-255..255`), `replace_color(color, reemplazo)`. |
| **Dibujo sobre la imagen (sin ventana ni frame)** | `clear(color)`, `draw_line(x0, y0, x1, y1, color)`, `draw_rectangle(x, y, ancho, alto, color)` (rectángulo positivo dentro de la imagen), `draw_circle(cx, cy, radio, color)`, `draw_text(texto, x, y, tamano, color)` (`tamano` `1..4096`). |
| **Fábricas** | `load_image(ruta)`, `image_from_memory(tipo, datos: string)`, `image_from_texture(ventana, textura)`, `image_from_screen(ventana)`, `image_from_image(imagen, recorte)`, `image_from_channel(imagen, canal)` (`0..3`), `image_from_text(texto, tamano, color)`, `gen_image_color`, `gen_image_checked`, `gen_image_white_noise`, `gen_image_perlin_noise`, `gen_image_cellular`, `gen_image_text`, `gen_image_gradient_linear(ancho, alto, direccion, inicio, fin)` (`direccion` `0..359`), `gen_image_gradient_radial(ancho, alto, densidad, interior, exterior)` y `gen_image_gradient_square(...)` (`densidad` `0..1`). |

> [!NOTE]
> Las dimensiones deben estar entre `1` y `16384`; en `gen_image_checked`,
> `checks_x`/`checks_y > 0`; en `gen_image_white_noise`, `factor` en `0..1`; en
> `gen_image_perlin_noise`, `escala > 0`; en `gen_image_cellular`,
> `tamano_celda > 0`.

## Texturas y render textures

`TextureHandle`: `is_valid`, `id`, `width`, `height`, `format`, `draw`,
`draw_v`, `draw_ex`, `draw_rec`, `draw_pro` (todos los de dibujo reciben
`ref<FrameGuard>`). Fábricas: `texture_from_image(ventana, imagen)` y
`load_texture(ventana, ruta)`.

`TextureHandle.update_from_image(ref<marco>, imagen)` actualiza los píxeles de
una textura desde una imagen válida del mismo tamaño; requiere un frame activo
y falla antes de llamar a OpenGL si las dimensiones no coinciden.

`RenderTextureHandle`: `is_valid`, `width`, `height`,
`with(ref<marco>, dibujar)`, `draw(ref<marco>, x, y, tint)`.
Fábricas: `render_texture(ventana, ancho, alto)` y
`render_texture_ex(ventana, ancho, alto, formato)` con dimensiones `1..16384` y
`PixelFormat` `1..25`.

```pengu
render = penguray::render_texture(ventana, 320, 180)
dibujar = (m: ref<penguray::FrameGuard>) -> void
  m.clear_background(rl::DARKBLUE)
  textura.draw(m, 20, 20)
penguray::with_frame((m: ref<penguray::FrameGuard>) -> void
  render.with(m, dibujar)
  render.draw(m, 40, 410))
```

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

## Mallas, materiales y modelos

`MeshHandle` (atado a la ventana): `is_valid`, `vertex_count`,
`triangle_count`, `bounding_box()`. Fábricas: `gen_mesh_cube`,
`gen_mesh_plane`, `gen_mesh_sphere`, `gen_mesh_cylinder`, `gen_mesh_cone`,
`gen_mesh_torus`, `gen_mesh_knot`, `gen_mesh_poly`; todas validan dimensiones
positivas, segmentos y finitud antes de generar. raylib 6.5 sube la malla a
GPU dentro de los generadores; el shim comprueba el `vaoId` y libera con
`UnloadMesh` en el destructor. El dibujo independiente es
`draw_mesh(ref<marco>, malla, material, transformacion)` (o
`pengumath::MatrixIdentity()`).

`MaterialHandle` (atado a la ventana): `is_valid`, `supports_maps`,
`set_texture(map_type, textura)`, `set_color(map_type, color)`,
`map_color(map_type)`, `set_value(map_type, valor)`, `map_value(map_type)`,
`set_param(indice, valor)`, `param(indice)` (mapas `0..10` vía
`MATERIAL_MAP_ALBEDO`, `MATERIAL_MAP_METALNESS`, `MATERIAL_MAP_NORMAL`,
`MATERIAL_MAP_ROUGHNESS`, `MATERIAL_MAP_OCCLUSION`, `MATERIAL_MAP_EMISSION`,
`MATERIAL_MAP_HEIGHT`, `MATERIAL_MAP_CUBEMAP`, `MATERIAL_MAP_IRRADIANCE`,
`MATERIAL_MAP_PREFILTER`, `MATERIAL_MAP_BRDF`; parámetros `0..3`). El estado
del material vive en un registro C con mutex; las texturas asignadas se
conservan con copias del `TextureHandle` dentro del material para impedir que
se liberen mientras el material las referencia. Fábrica:
`material_default(ventana)`.

`ModelHandle` (atado a la ventana): `is_valid`, `mesh_count`,
`material_count`, `bounding_box()`, `draw`, `draw_ex`, `draw_wires`,
`draw_wires_ex` (reciben `ref<FrameGuard>`), más operaciones mutables
`set_mesh_material(malla, material)`, `set_texture(material, map_type,
textura)`, `set_color(material, map_type, color)`, `set_value(material,
map_type, valor)`, `set_param(material, indice, valor)`. Todas validan índices
y conservan las texturas asignadas al modelo. Fábricas: `load_model(ventana,
ruta)`, `model_from_cube(ventana, ancho, alto, fondo)`,
`model_from_sphere(ventana, radio, anillos, sectores)` y
`model_from_plane(ventana, ancho, largo, resolucion_x, resolucion_z)`.

```pengu
mut material = penguray::material_default(ventana)
material.set_texture(penguray::MATERIAL_MAP_ALBEDO, textura)
malla = penguray::gen_mesh_cube(ventana, float::from(1.0), float::from(1.0), float::from(1.0))
penguray::draw_mesh(ref(marco), malla, material, pengumath::MatrixIdentity())
```

## Callbacks

Los callbacks seguros se instalan con guardas RAII. PenguScript solo permite
pasar como callback una función de nivel superior (o un `const` de nivel
superior) con la firma exacta; no hay closures con capturas.

- `penguray::set_trace_callback(fn: TraceCallback) -> TraceGuard` instala un
  receptor de `TraceLog`. El shim C recibe el `va_list` real de raylib, lo
  formatea con `vsnprintf` en un búfer de 1024 bytes y entrega `(nivel,
  mensaje)` como tipos seguros. Solo puede haber un `TraceGuard` activo; el
  destructor restaura el callback nulo. Puede invocarse desde el hilo que emite
  el log (incluido el hilo de audio). Un pánico dentro del callback imprime el
  pánico y aborta el proceso.
- `penguray::set_audio_stream_callback(stream, fn: AudioSampleCallback) ->
  AudioStreamCallbackGuard` procesa muestras de un `AudioStreamHandle` con
  `fn(frame: uint32_t, canal: uint32_t, muestra: float) -> float`. El shim
  convierte el búfer nativo (8/16/32 bits, `1..8` canales) a muestras
  normalizadas `[-1, 1]`, llama al callback escalar y escribe de vuelta
  recortando a `[-1, 1]`. Se ejecuta en el hilo de audio: no llames a la API
  gráfica, a funciones bloqueantes ni a otro callback de audio desde él. Solo
  puede haber un callback de stream activo a la vez; el guard retiene una copia
  del stream y limpia el callback en su destructor.

```pengu
seguir = (nivel: int, mensaje: string) -> void
  if not mensaje.is_empty()
    io::println("[#{nivel}] #{mensaje}")

main = -> void
  guardia = penguray::set_trace_callback(seguir)
  // ... el callback se desinstala al salir del ámbito
```

- `penguray::set_audio_stream_processor(stream, fn: AudioSampleCallback) ->
  AudioStreamProcessorGuard` y `set_audio_mixed_processor(fn) ->
  AudioMixedProcessorGuard` procesan el búfer en formato float32 estéreo del
  dispositivo (raylib mezcla en float32; no se asume el `sampleSize` del
  stream). Igual que el callback de stream, solo hay un procesador activo por
  categoría y se ejecutan en el hilo de audio; los guards retienen el stream
  (cuando aplica) y se desinstalan al destruirse.
- `penguray::set_save_text_file_callback(fn: SaveTextCallback) ->
  SaveTextFileGuard` con `fn(ruta, texto) -> bool` intercepta el guardado de
  texto de raylib. El shim C copia la cadena recibida antes de cruzar a
  PenguScript; el guard desinstala el callback al salir. Un callback falso
  indica fallo de escritura a raylib.
- Siguen sin envolver los callbacks binarios de carga/guardado
  (`SetLoadFileDataCallback`, `SetSaveFileDataCallback`, etc.) y los de
  carga de texto: sus búferes y ownership pertenecen al usuario y quedan en los
  bindings crudos con `unsafe`.

### Shaders, mallas dinámicas y animaciones

- `MaterialHandle.set_shader(shader)` y `ModelHandle.set_shader(material,
  shader)` asignan un `ShaderHandle` validado; ambos handles conservan una
  copia del shader para impedir que se libere mientras el material/modelo lo
  usa. `ModelHandle.generate_tangents(malla)` valida el índice y genera
  tangentes con `GenMeshTangents`.
- `MeshHandle.update_buffer(indice, datos, offset)` valida el índice de búfer
  `0..8`, datos no vacíos y offset no negativo, y llama a `UpdateMeshBuffer`
  (útil para mallas dinámicas). `TextureHandle.draw_npatch(info: rl::NPatchInfo,
  destino, origen, rotacion, tint)` dibuja 9-slice dentro de un frame activo;
  `FrameGuard` añade `draw_rectangle_pro` y `draw_circle_gradient`.
- `load_model_animations(ventana, ruta)` devuelve un `ModelAnimationSetHandle`
  RAII: `count()`, `name(i)`, `bone_count(i)`, `keyframe_count(i)`,
  `compatible_with(modelo, i)`, `update(modelo, i, frame)` y
  `update_blended(modelo, i, frame, j, frame_b, mezcla)`; valida índices,
  frames finitos y mezcla `0..1`. El uso indebido de un `material`/modelo
  contra animaciones incompatibles falla con pánico antes de raylib.
- `set_window_icon(ventana, imagen) -> bool` asigna el icono de la ventana a
  partir de una imagen válida. `TextureHandle.update_from_image` y
  `update_rec_from_image` exigen que el formato de la imagen coincida con el de
  la textura.

## Audio

`AudioDevice`: `is_ready()`, `set_master_volume(volumen)` (`0..1`).

- `WaveHandle` (CPU, sin contexto): `is_valid`, `frame_count`, `sample_rate`,
  `channels`, `sample_size`, `to_sound(deviceo)`, `save(ruta)`,
  `samples_i16()` (copia las muestras de una onda de 16 bits). Fábricas
  `load_wave(ruta)` y `wave_from_memory(tipo, datos: string)`; `datos` no
  vacío y <= `int`.
- `SoundHandle`: `is_valid`, `play`, `stop`, `pause`, `resume`, `is_playing`,
  `set_volume`/`set_pan` (`0..1`/`-1..1`), `set_pitch` (>0) y `alias()`
  (crea un alias ligero con `LoadSoundAlias` que se libera con
  `UnloadSoundAlias`). Fábricas `load_sound(deviceo, ruta)`,
  `sound_from_wave(deviceo, onda)`, `WaveHandle.to_sound(deviceo)`.
- `MusicHandle`: `is_valid`, `play`, `update`, `stop`, `pause`, `resume`,
  `is_playing`, `seek` (>=0), `set_volume`/`set_pan`/`set_pitch`,
  `time_length`, `time_played`. Fábricas `load_music(deviceo, ruta)` y
  `music_from_memory(deviceo, tipo, datos: string)`. La versión en memoria
  conserva una copia propia del archivo en C porque los decodificadores de
  raylib retienen punteros al búfer original; el destructor libera la copia y
  descarga la música.
- `AudioStreamHandle`: `is_valid`, `play`, `pause`, `resume`, `stop`,
  `is_playing`, `is_processed`, `set_volume`/`set_pan`/`set_pitch`,
  `update(datos: string, frames: int)`, `update_f32(muestras: vector<float>)`
  y `update_i16(muestras: vector<int16_t>)`. Fábrica
  `load_audio_stream(deviceo, sample_rate, sample_size, canales)` con tasa
  `1..192000`, `sample_size` en `{8, 16, 32}` y `canales` en `1..8`.
  `update` exige `frames > 0` y que la longitud de `datos` sea exactamente
  `frames * canales * (sample_size / 8)`; el shim C vuelve a validarlo antes
  de copiar. `update_f32` y `update_i16` exigen que la cantidad de muestras
  sea no vacía y múltiplo de los canales del stream.
- `set_audio_stream_buffer_size_default(frames)` fija el tamaño por defecto del
  búfer de los streams (`> 0`).
- `music_effects(musica) -> MusicEffectsHandle`: cadena de efectos integrada
  sobre el stream de una música. `enable_lowpass(activo, cutoff = 70/44100)` y
  `enable_delay(activo)` (retardo de un segundo) se pueden activar o desactivar
  en caliente; el destructor desengancha ambos procesadores.
- `mixed_exponent(exponente = 1.0) -> MixedExponentHandle`: procesador mixto
  con distorsión `sign(x) * |x|^exponente`; `set_exponent(nuevo)` y
  `average_volume(i)` (`0..399`) exponen el historial de volumen medio. El
  destructor desengancha el procesador. Solo puede existir una cadena de
  efectos de música y un procesador mixto activos a la vez.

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
propiedades (ver [`docs/pengugui.md`](pengugui.md)).

## Ventana ampliada, guards y dibujo

`Window(ancho, alto, titulo, config_flags = 0, exit_key = -1, native_size = false)` aplica
`SetConfigFlags`/`SetExitKey` antes de abrir la ventana. Con `native_size = true`
(en Android) se abre al tamaño real de la pantalla usando `InitWindow(0, 0, ...)`;
en escritorio esa opción falla porque no hay tamaño nativo que consultar. Métodos de estado:
`render_width/height`, `position`, `set_position`, `scale_dpi`,
`is_fullscreen/hidden/minimized/maximized/focused/resized`,
`maximize/minimize/restore`, `toggle_borderless` y `set_exit_key`.

- **Monitores:** `monitor_count`, `current_monitor`, `set_monitor`,
  `monitor_position`, `monitor_width/height`, `monitor_physical_width/height`,
  `monitor_refresh_rate`, `monitor_name` con índice validado.
- **Cursor y ratón:** `show/hide/disable/enable_cursor`,
  `is_cursor_hidden`, `is_cursor_on_screen`, `set_mouse_cursor` (`0..10`),
  `set_mouse_position`, `set_mouse_offset`, `set_mouse_scale`,
  `mouse_wheel_v`.
- **Gamepad:** `gamepad_available`, `gamepad_name`,
  `gamepad_button_pressed/down/released/up`, `gamepad_button_pressed_any`,
  `gamepad_axis_count`, `gamepad_axis_movement`, `set_gamepad_mappings`,
  `set_gamepad_vibration` (gamepad `0..3`, botón `0..30`, eje `0..7`).
- **Táctil y gestos:** `touch_count`, `touch_position`, `touch_point_id`,
  `gesture_detected`, `current_gesture`, `gesture_hold_duration`,
  `gesture_drag_vector/angle`, `gesture_pinch_vector/angle`,
  `set_gestures_enabled`.
- **Portapapeles:** `set_clipboard_text`, `clipboard_text`, y las funciones
  libres `clipboard_image()`, `set_clipboard_image(imagen)`.

Guards RAII nuevos, todos requieren `ref<FrameGuard>` y rechazan anidamiento:
`with_mode2d(ref(marco), Camera2D, dibujar)`, `with_blend(ref(marco), modo 0..5,
dibujar)` y `with_scissor(ref(marco), x, y, ancho, alto, dibujar)`.
`penguray::camera2d(offset, target, rotation, zoom)` es una fábrica de
`Camera2D` con parámetros opcionales cuyos valores por defecto son
`offset=(0, 0)`, `target=(0, 0)`, `rotation=0` y `zoom=1`; valida que las
posiciones sean finitas, que `rotation` sea finita y que `zoom` sea positivo.
Otras fábricas de valores raylib con parámetros opcionales:
- `penguray::rectangle(x, y, width, height)` (todos `0` por defecto): valida
  coordenadas finitas y dimensiones no negativas.
- `penguray::camera3d(position, target, up, fovy, projection)`: por defecto
  `(0, 0, 0)`, `(0, 0, -1)`, `(0, 1, 0)`, `45` y proyección `0`; valida
  vectores finitos, `fovy` finito y positivo y proyección `0`/`1`.
- `penguray::ray(origin, direction)` y `penguray::bounding_box(min, max)`:
  ambos vectores `(0, 0, 0)` por defecto y validados como finitos.

`FrameGuard` añade primitivas 2D (`draw_fps`, gradientes de rectángulo,
`draw_rectangle_rounded_lines`, `draw_poly_lines(_ex)`, `draw_ellipse`,
`draw_ellipse_lines_ex`, `draw_ring`, `draw_ring_lines`,
`draw_circle_sector`, `draw_circle_sector_lines_ex`) y 3D (`draw_cube(_wires)`,
`draw_sphere(_wires)`, `draw_cylinder(_ex/_wires_ex)`, `draw_capsule(_wires)`,
`draw_plane`, `draw_line_3d`, `draw_ray`, `draw_bounding_box`). Las funciones
libres `draw_text_pro`, `draw_billboard`, `penguray::draw_mesh` y
`penguray::draw_mesh_instanced` complementan el dibujo con recursos.

Utilidades puras sin `unsafe`: colores (`fade`, `color_to_int`,
`color_normalize`, `color_from_hsv`, `color_tint`, `color_brightness`,
`color_contrast`, `color_alpha`, `color_alpha_blend`, `color_lerp`,
`color_from_int`), tiempo/azar (`time_now`, `wait_time`, `set_random_seed`,
`random_value`), colisiones 2D/3D (`check_collision_*`, `collision_rec`,
`ray_collision_*`) y conversiones de cámara (`world_to_screen(_ex)`,
`screen_to_world_ray(_ex)`, `world_to_screen_2d`, `screen_to_world_2d`,
`camera_matrix`). `TextureHandle` añade `set_filter`, `set_wrap`,
`generate_mipmaps` y `update_rec_from_image`; `WaveHandle` añade `sample_size`,
`export_as_code`, `copy`, `cropped` y `formatted`; `FontHandle` añade
`glyph_index`, `glyph_atlas_rec`, `export_as_code` y `load_font_from_memory`;
`MeshHandle` añade exportación y `gen_mesh_hemisphere`/`heightmap`/`cubicmap`.

## Rendimiento, assets y novedades 0.9

- **Dibujo avanzado:** `FrameGuard.draw_triangle_fan`, `draw_triangle_strip`,
  `draw_triangle_strip_3d` y `draw_spline(puntos, grosor, tipo, color)` con
  `tipo` 0 lineal, 1 base, 2 Catmull-Rom, 3 Bézier cuadrática y 4 Bézier
  cúbica. `draw_mesh_instanced(ref<marco>, malla, material, vector<Matrix>)`
  dibuja instancias con validación de malla/material y lista no vacía.
- **Shaders:** `ShaderHandle.set_float_array`, `set_int_array`,
  `set_vec2_array`, `set_vec3_array` y `set_vec4_array` usan `SetShaderValueV`
  a través del shim C con localización validada y vector no vacía.
- **Imágenes:** `image_colors()` devuelve todos los píxeles como
  `vector<Color>`, `image_palette(maximo)` la paleta, `export_memory(tipo)`
  codifica a memoria (`".png"`), `convolve(kernel, tamano)` aplica una
  convolución cuadrada y `draw_image(origen, x, y, tint)` compone otra imagen
  de forma transaccional. `load_image_anim`/`image_anim_from_memory` devuelven
  `ImageAnimHandle` con `frame_count()` e `image()`.
- **Fuentes:** `glyph_info(codepoint)`, `measure_codepoints`,
  `draw_codepoints` y `load_font_from_memory_ex(..., codepoints)` para cargar
  y dibujar por puntos de código Unicode.
- **Tiempo:** `time_now()` y `wait_time(segundos)` usan un reloj monotónico C
  (`clock_gettime`/`nanosleep`) independiente de GLFW; `frame_time()` expone
  `GetFrameTime` para el bucle de juego.
- **Audio y callbacks:** los callbacks/procesadores usan punteros atómicos en
  el shim C. `tests/audio_runtime.pengu` verifica en dispositivo real los
  callbacks de stream en 8/16/32 bits y los procesadores de stream y mezcla
  (`PENGU_SKIP_AUDIO=1` lo omite si no hay dispositivo). Los callbacks de
  carga de archivos de texto no se envuelven porque PenguScript 0.4.0 no
  soporta de forma segura callbacks C que devuelvan `string`; el guardado de
  texto sí está envuelto con `set_save_text_file_callback`.
- **Producción:** `tests/benchmark.pengu` + `scripts/benchmark.sh`,
  `tests/stress.pengu`, vertical slice `examples/game_slice.pengu` y workflow
  de CI Linux en `.github/workflows/verify.yml`.

## Formas, vértices y mezcla personalizada

`penguray::VERTEX_LINES`, `VERTEX_TRIANGLES` y `VERTEX_QUADS` identifican los
modos de `with_vertices(ref<marco>, modo, dibujar)`. El callback recibe un
`VertexBatchGuard` con `set_color(color)`, `color_f(r, g, b, a)`,
`vertex(Vector2)`, `vertex_xy(x, y)` y `tex_coord(u, v)`; `rlEnd` se ejecuta en
el destructor de la guarda aunque el callback entre en pánico.

Para dibujar con la textura de formas de raylib se usa
`with_shapes_texture(ref<marco>, dibujar)` junto a `shapes_texture_rect()`,
`shapes_texture_width()` y `shapes_texture_height()`. La textura se restaura a
0 al salir. `with_custom_blend(ref<marco>, origen, destino, ecuación, dibujar)`
acepta `BLEND_ZERO`, `BLEND_ONE`, `BLEND_SRC_ALPHA`, `BLEND_ONE_MINUS_SRC_ALPHA`
como factores y `BLEND_ADD`, `BLEND_MIN`, `BLEND_MAX` como ecuación; vacía el
lote y restaura `BLEND_ALPHA` al terminar. `FrameGuard` también añade
`draw_spline_segment`, `draw_line_bezier`, `draw_line_dashed`,
`draw_triangle_lines(_ex)`, `draw_circle_lines_v`, `draw_ellipse_v`,
`draw_ellipse_lines_v`, `draw_circle_sector_lines`, `draw_ring_lines_v`,
`enable_backface_culling()` y `disable_backface_culling()`.
`measure_text(texto, tamano)` y `measure_text_ex(fuente, texto, tamano,
espaciado)` completan la medición de texto.

## Texto, fuentes y shaders de texto

`FontHandle` añade `texture_width()`, `texture_height()`, `set_filter(filtro)`
(0..5), `gen_mipmaps()`, `codepoints()` (valores de glifo como `vector<int>`),
`draw_codepoint(ref<marco>, codepoint, posicion, tamano, color)`,
`draw_atlas(ref<marco>, x, y, color)` y
`draw_atlas_pro(ref<marco>, origen, destino, pivote, rotacion, color)`.

Cargas y ajustes nuevos: `load_font_asset(ventana, ruta)` (envuelve `LoadFont`,
útil para BMFont `.fnt`), `load_font_ex_count(ventana, ruta, tamano, cantidad)`,
`load_font_codepoints(ventana, ruta, tamano, codepoints)`,
`load_font_sdf(ventana, ruta, tamano)` y
`set_text_line_spacing(espaciado)`. Para cargar un shader solo con fragmento se
usa `load_shader_fragment(ventana, ruta_fs)`.

Utilidades puras de texto (sin `unsafe`): `text_to_upper`, `text_to_lower`,
`text_to_pascal`, `text_to_snake`, `text_to_camel`, `text_replace`,
`text_insert`, `text_remove_spaces`, `text_split(texto, delimitador)`,
`text_codepoint_count`, `text_codepoints`, `text_from_codepoint`,
`text_subtext` y `text_find_index`. Para formato dinámico se recomienda la
interpolación de PenguScript o `std/format`; `rl::TextFormat` no está envuelto
porque es variádico en C.

## Shaders, render targets y modelos ampliados

`ShaderHandle` añade `set_location_index(indice, loc)` y
`location_index(indice)` para las entradas de `shader.locs[]` (por ejemplo
`rl::SHADER_LOC_MAP_ALBEDO`), `set_sampler(loc, unidad)` para enlazar samplers
en unidades concretas, `set_ivec3_array(loc, valores)` para arrays de enteros
tripletes (`palette_switch`) y `set_depth_texture(loc, objetivo)` para enlazar
la textura de profundidad de un `DepthRenderTextureHandle`. Las funciones
`set_cull_face(CULL_FACE_FRONT | CULL_FACE_BACK)`, `enable_depth_test()`,
`disable_depth_test()`, `default_shader_id()` y `file_mod_time(ruta)`
completan el control de caras, la prueba de profundidad manual, la detección
del shader por defecto y la recarga de shaders.

`penguray::depth_render_texture(ventana, ancho, alto, con_color = true)` crea
un framebuffer con textura de profundidad (y color RGBA8 opcional). Su
`DepthRenderTextureHandle` ofrece `is_valid`, `width`, `height`, `has_color`,
`with(ref<marco>, dibujar)`, `draw_color`, `draw_color_rec`, `draw_depth`,
`draw_depth_rec`, `draw_depth_pro`, `set_filter` y `generate_mipmaps`. Los
métodos `draw_depth*` dibujan solo la textura de profundidad; para usarla como
sampler se pasa al shader con `set_depth_texture`.

`RenderTextureHandle` añade `generate_mipmaps()` y
`update_rec_from_image(ref<marco>, recorte, imagen, src_x, src_y)`. `ImageHandle`
incorpora `mut draw_pixel(x, y, color)` para mutar la imagen en sitio y
`MeshHandle.mut set_texcoords2(vector<rl::Vector2>)` para subir el atributo de
coordenadas de luz usado por `lightmap_rendering`.

`MaterialHandle` y `ModelHandle` amplían sus getters/ajustes de mapas:
`has_map_texture`, `map_texture`/`get_map_texture`, `map_value`, `map_color`,
`set_map_filter` y `set_map_wrap`. `ModelHandle` añade
`mut set_transform(Matriz)`, `mut reset_shader(material)` y la fábrica
`model_from_torus(ventana, radio, segmentos_anillo, lados)`. `FrameGuard`
añade `draw_cube_v`, `draw_cube_wires_v` y `draw_sphere_ex` para dibujar cajas
y esferas con vector de posición y tamaño.

Para luces direccionales, puntuales o focos se usa `src/pengulights.pengu`
(ver [`docs/pengulights.md`](pengulights.md)). `CameraRig.mut orbit(angulo)` rota la cámara
alrededor de su objetivo en el eje Y, como sustituto seguro de
`UpdateCamera(..., CAMERA_ORBITAL)`. `Window.key_pressed_repeat(tecla)` expone
la repetición de teclado.

## Límites

> [!WARNING]
> La API segura cubre recursos, dibujo 2D/3D, ventana/entrada, imágenes,
> mallas/materiales/modelos, animaciones de modelos, audio con callbacks y
> procesadores, fuentes, shaders, callbacks de traza/guardado de texto y
> utilidades matemáticas. Siguen siendo necesarios los bindings crudos para
> callbacks binarios o de carga de archivos, `rlgl` de bajo nivel, eventos de
> automatización, VR y utilidades `Mem*`. Para eso se usa `native/raylib.d`
> dentro de `unsafe`. El paquete está verificado en Linux x64 LP64 y el CI usa
> Xvfb; no se promete compatibilidad con otras ABI o plataformas sin verificar.

---

<div align="center">

[← Índice de docs](README.md) · [README principal](../README.md) · [pengugui →](pengugui.md)

</div>
