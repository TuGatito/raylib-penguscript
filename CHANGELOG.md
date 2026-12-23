# Changelog

## Sin publicar

### Añadido

- En Android, `InitPlatform` y los eventos de foco/ventana activan el modo
  inmersivo (`IMMERSIVE_STICKY`, sin barras de sistema), dibujan detrás del
  recorte de pantalla y mantienen la pantalla encendida mientras la app está
  en primer plano. Evita que la barra de navegación por gestos tape controles
  en el borde inferior.

- `Window(..., native_size = true)` y `rp_window_open_native_config` abren la
  ventana con el tamaño nativo de la pantalla en Android mediante
  `InitWindow(0, 0, titulo)`. Evita el camino de escalado de raylib en Android,
  donde los rectángulos de recorte (`BeginScissorMode`) no se transforman y
  recortan textos de la interfaz. En escritorio devuelve fallo controlado.

Todos los cambios relevantes de este proyecto se documentan aquí. El formato
sigue [Keep a Changelog](https://keepachangelog.com/es/1.0.0/) y el proyecto
usa [versionado semántico](https://semver.org/lang/es/).

## 0.8.0 — 2026-12-17

### Añadido

- Animaciones de modelos RAII: `load_model_animations`, `ModelAnimationSetHandle`
  (`count`, `name`, `bone_count`, `keyframe_count`, `compatible_with`,
  `update`, `update_blended`) con validación de índices, frames y mezcla.
- `MaterialHandle.set_shader` y `ModelHandle.set_shader` conservando copias del
  shader; `ModelHandle.generate_tangents` y `MeshHandle.update_buffer` para
  mallas dinámicas.
- `TextureHandle.draw_npatch` para 9-slice, `FrameGuard.draw_rectangle_pro`,
  `FrameGuard.draw_circle_gradient` y `set_window_icon`.
- Procesadores de audio seguros (`set_audio_stream_processor`,
  `set_audio_mixed_processor`) con slots únicos y guardas RAII, y callback de
  guardado de texto (`set_save_text_file_callback`) con copia segura de la
  cadena.
- Validación de formato imagen/textura en `update_from_image` y
  `update_rec_from_image`.

### Corregido

- `UnloadMaterial`/`UnloadModel` ya no descargan shaders ni texturas propiedad
  de handles PenguScript: el shim C sustituye sus IDs por los recursos por
  defecto antes de liberar, evitando dobles descargas al destruir recursos
  compartidos.
- El callback de guardado de texto usa un trampolín C con `const char*` y copia
  la cadena antes de cruzar a PenguScript.

### Probar

- Tests ampliados de animaciones/shader/mesh dinámico/NPatch/icono en
  `tests/graphics.pengu`, callbacks de procesadores y guardado de texto en
  `tests/callbacks.pengu`, y verificación completa con `scripts/verify.sh`.

## 0.7.0 — 2026-12-17

### Añadido

- `Window`: constructor con `config_flags`/`exit_key` (aplica
  `SetConfigFlags`/`SetExitKey` antes de abrir), estado/posición/DPI,
  monitores validados, cursor, ratón (offset/escala/rueda V), gamepad,
  táctil/gestos y portapapeles de texto/imagen.
- Guards RAII con comprobación C de anidamiento: `with_mode2d`, `with_blend`
  (modos `0..5`) y `with_scissor`; nuevas primitivas 2D/3D en `FrameGuard`
  (gradientes, redondeados, polígonos, elipses, anillos, sectores, cubos,
  esferas, cilindros, cápsulas, planos, líneas 3D, rayos y bounding boxes).
- Funciones libres seguras: `draw_text_pro`, `draw_billboard`, colores,
  tiempo/azar, colisiones 2D/3D/rayos y conversiones de cámara.
- `TextureHandle`: `set_filter`, `set_wrap`, `generate_mipmaps`,
  `update_rec_from_image`; `MeshHandle`: exportación y generadores
  `hemisphere`/`heightmap`/`cubicmap`; `WaveHandle`: `sample_size`,
  `export_as_code`, `copy`, `cropped`, `formatted`; `FontHandle`:
  `glyph_index`, `glyph_atlas_rec`, `export_as_code` y
  `load_font_from_memory`; `load_image_raw`.
- Pruebas nuevas de utilidades puras, guards anidados (mode2d/blend/scissor),
  primitivas de dibujo y recursos ampliados; documentación y límites
  actualizados.

## 0.9.1 — 2026-12-17

### Corregido

- Finales de línea normalizados a LF mediante `.gitattributes` y checksum
  vendorizado de raylib actualizado en `pengu.toml`; esto corrige el fallo de
  `pengu audit` (E0326) en clones limpios y en GitHub Actions.
- README y `docs/penguray.md` sin límites obsoletos sobre animaciones,
  procesadores o callbacks ya envueltos.

### Añadido y verificado

- `tests/animation_runtime.pengu` y GLB mínimo vendorizado
  (`tests/fixtures/animated_triangle.glb`) con carga, compatibilidad,
  actualización, mezcla y dibujo real.
- Escenario de runtime `incompatible_animation` en `tests/guard_failures.pengu`
  y `scripts/check-runtime-contracts.sh`.
- `tests/stress_graphics.pengu`, `tests/benchmark_graphics.pengu` y
  `scripts/benchmark_graphics.sh` para estrés/benchmark gráfico 3D con
  instancing; integrados en `scripts/verify.sh` y en el workflow Linux/Xvfb.

## 0.9.0 — 2026-12-17

### Añadido

- Dibujo 3D/2D avanzado: `FrameGuard.draw_triangle_fan`,
  `draw_triangle_strip`, `draw_triangle_strip_3d`, `draw_spline` (lineal,
  base, Catmull-Rom y Bézier cuadrática/cúbica) y
  `draw_mesh_instanced` con `vector<Matrix>`.
- `ShaderHandle.set_float_array`, `set_int_array`, `set_vec2_array`,
  `set_vec3_array` y `set_vec4_array` mediante `SetShaderValueV` en el shim C.
- Imágenes: `image_colors`, `image_palette`, `export_memory`, `convolve`,
  `draw_image`, `load_image_anim`, `image_anim_from_memory` y
  `ImageAnimHandle`.
- Fuentes: `glyph_info`, `measure_codepoints`, `draw_codepoints` y
  `load_font_from_memory_ex` con lista de puntos de código.
- `frame_time()`; `time_now()`/`wait_time()` ahora usan reloj monotónico y
  `nanosleep` en C, independientes de GLFW (antes `WaitTime` se colgaba sin
  ventana abierta).
- Callbacks y procesadores de audio con punteros atómicos en C;
  `tests/audio_runtime.pengu` prueba runtime real en 8/16/32 bits y
  procesadores de stream y mezcla.
- `tests/stress.pengu`, `tests/benchmark.pengu`, `scripts/benchmark.sh`,
  vertical slice `examples/game_slice.pengu` y CI Linux con Xvfb en
  `.github/workflows/verify.yml`.
- `tests/headless.pengu` y `tests/graphics.pengu` ampliados con colores,
  paleta, exportación, convolución, splines, instancing, arrays de shader y
  fuentes por codepoints.

### Documentación

- `docs/penguray.md` y README actualizados con las APIs 0.9 y límites reales;
  los callbacks de carga de texto quedan documentados como no envueltos por la
  limitación de retorno `string` de PenguScript 0.4.0.

### Verificado

- `scripts/verify.sh` completo y `scripts/benchmark.sh`.

## 0.6.0 — 2026-12-17

### Añadido

- `penguray`: mutación y procesamiento seguro de imágenes (`crop`, `resize`,
  `resize_nn`, `resize_canvas`, `format_to`, `to_pot`, `alpha_*`, `blur`,
  `mipmaps`, `dither`, `flip_*`, `rotate*`, `tint`, `invert`, `grayscale`,
  `contrast`, `brightness`, `replace_color`), acceso y dibujo de píxeles
  (`pixel_color`, `set_pixel`, `clear`, `draw_line`, `draw_rectangle`,
  `draw_circle`, `draw_text`), nuevas fábricas (`image_from_image`,
  `image_from_channel`, `image_from_text`, `gen_image_gradient_linear`,
  `gen_image_gradient_radial`, `gen_image_gradient_square`) y
  `TextureHandle.update_from_image`. Las mutaciones son transaccionales sobre
  un registro C con mutex: los alias ven el cambio y un fallo de validación
  conserva la imagen original.
- `MeshHandle` (`gen_mesh_cube/plane/sphere/cylinder/cone/torus/knot/poly`,
  bounding box, `draw_mesh`), `MaterialHandle` (`material_default`,
  `set_texture/color/value/param`, `map_color`, `map_value`, `supports_maps`)
  y ampliación de `ModelHandle` (`bounding_box`, `model_from_sphere`,
  `model_from_plane`, `set_mesh_material`, `set_texture`, `set_color`,
  `set_value`, `set_param`), con validación de índices y retención de texturas.
- Callbacks seguros con guardas RAII: `set_trace_callback` (formatea el
  `va_list` real en un shim C acotado) y `set_audio_stream_callback` (procesa
  muestras normalizadas en el hilo de audio con un único callback activo a la
  vez). Los callbacks solo pueden ser funciones de nivel superior con la firma
  exacta; un pánico en el callback aborta el proceso porque no se puede
  desenredar a través de C.
- Pruebas nuevas: imagen compartida/mutada y callback de traza en
  `tests/headless.pengu`, mallas/materiales/modelos/actualización de textura en
  `tests/graphics.pengu`, compilación de callbacks en `tests/callbacks.pengu`,
  escenario de imagen inválida en `tests/guard_failures.pengu` y contratos
  non-`Send` para materiales, mallas y modelos.

### Cambiado

- Los módulos públicos seguros se renombraron: `raylib_ext` → `penguray`,
  `raygui_ext` → `pengugui`, `rcamera_ext` → `pengucam`, `raymath_ext` →
  `pengumath`. El paquete y el repositorio siguen llamándose
  `raylib-penguscript`; los bindings crudos de `native/` no cambian.
- Documentación y ejemplos actualizados a los nuevos módulos, con secciones
  nuevas de imágenes, mallas/materiales/modelos y callbacks en README y
  `docs/penguray.md`.

### Documentación

- Las guías y ejemplos de consumidor importan el binding por su alias de
  dependencia sin `std/`: `raylib_penguscript/...` (alias por defecto) o
  `raylib/...` con `--name raylib`. `std/` queda reservado para la biblioteca
  estándar del compilador.

### Verificado

- `scripts/verify.sh` completo con formato, diagnósticos, auditoría, bindgen,
  cobertura, contratos, headless, handles inválidos, graphics y contratos de
  runtime.

## 0.5.0

### Seguridad y correcciones

- Validación segura de estilos `.rgs` en el shim C: se comprueban firma,
  versión, `propertyCount`, longitudes, `controlId` (`0..15`),
  `propertyId` (`0..23`) y secciones de fuente; las propiedades se aplican
  directamente con `GuiSetStyle` validadas sin usar el parser nativo de raygui
  (que no comprobaba límites y permitía lecturas/escrituras fuera de rango).
  `load_style` devuelve `bool` y `load_style_from_memory` devuelve `false` ante
  cualquier estructura inválida. Los estilos con fuente personalizada se
  rechazan y se recomienda `with_font`.
- Política uniforme para handles inválidos: los métodos de acción comprueban
  `is_valid()` antes de cruzar a raylib (`ImageHandle.duplicate`,
  `ImageHandle.save_as_code`, `image_from_texture`, `font_from_image`,
  `MusicHandle.stop/seek`, `WaveHandle.save`, uniforms de shader, etc.);
  `save`/`save_as_code` devuelven `false` si el recurso no es válido.
- Validación de `NaN`/infinito en parámetros flotantes validados y límite de
  tamaño de fuente (`1..4096`).
- `with_font` guarda y restaura la fuente GUI anterior en lugar de forzar
  siempre la fuente por defecto.

### Añadido

- `src/pengumath.pengu`: wrappers seguros de las 146 funciones de `raymath`,
  sin `raw<T>` ni `unsafe`; las tres funciones con parámetros de salida
  devuelven runes (`OrthoNormalized`, `AxisAngle`, `MatrixDecomposition`).
- `Window`: helpers seguros de tamaño/título/opacidad/foco y entrada de
  teclado, ratón y caracteres.
- `FrameGuard`: primitivas de dibujo 2D validadas (líneas, rectángulos,
  círculos, triángulos y polígonos).
- `ShaderHandle`: setters de uniforms tipados (`set_float`, `set_int`,
  `set_vec2/3/4`, `set_matrix`, `set_texture`).
- `try_load_*` con `Result<T, string>` para cargas de imágenes, texturas,
  fuentes, shaders, modelos, ondas, sonidos, música y audio streams.
- `tests/invalid_handles.pengu`, fixtures adversariales de estilos `.rgs` en
  `tests/fixtures/` y nuevos escenarios de runtime para handles inválidos.
- Documentación actualizada (`docs/pengumath.md`, guías de capas y README).

### Verificado

- `scripts/verify.sh` completo con formato, diagnósticos, auditoría, bindgen,
  cobertura, contratos, headless, handles inválidos, graphics, fixtures de
  estilos y contratos de runtime.
- `pengu audit --unsafe --json` ejecutado para revisar el inventario interno.
- `pengu add` probado en proyecto nuevo con `--version "^0.5.0"`.

## 0.4.1

### Correcciones

- `pengugui::load_style_from_memory` distingue ahora un búfer inválido
  (`false`, incluida una firma incorrecta de 12 o más bytes) de una carga
  prohibida por `with_font` activo (pánico). El shim C devuelve `1` cargado,
  `0` argumento/búfer inválido y `-1` prohibido con fuente GUI activa para
  `rp_gui_load_style`, `rp_gui_load_style_default` y
  `rp_gui_load_style_from_memory`.
- `rp_load_font_ex_utf8` valida UTF-8 estricto (continuaciones, secuencias
  overlong, surrogados y rango Unicode) y devuelve una fuente inválida ante
  secuencias malformadas.
- `rp_music_stream_from_memory` rechaza el caso `ctxData == NULL` para evitar
  colisiones de identidad en la lista de copias propias.
- Ampliados los `_Static_assert` de ABI LP64 del shim C a todas las estructuras
  cruzadas por la capa nativa (`Camera3D`, `Camera2D`, `Shader`, `Mesh`,
  `Material`, `Model`, `ModelAnimation`, `Ray`, `RayCollision`, `BoundingBox`,
  `Wave`, `Sound`, `Music`, `Matrix`, `Rectangle`, `GuiStyleProp`, entre otras).
- `pengucam` delega las operaciones de `Camera3D` en funciones del shim C
  que reciben y devuelven la cámara por valor; ya no usa `raw<Camera3D>` ni
  importa `native/rcamera.d`.
- Documentación corregida: `CameraRig` no es `Send` con el checker actual
  porque contiene un rune importado de los bindings; la restricción es
  conservadora.

### Añadido

- `scripts/check-bindings.sh`: comprueba que los cinco `.d.pengu` cubren todas
  las funciones de sus cabeceras vendorizadas y que el shim C y su `.d.pengu`
  declaran exactamente las mismas funciones.
- `scripts/check-runtime-contracts.sh` y `tests/guard_failures.pengu`: prueban
  pánicos controlados y cierre limpio de ventana para frames/modos/fuente
  anidados y cambio de estilo con `with_font`.
- `scripts/check-contracts.sh` ampliado con contratos de `Send`/captura de
  guards y comprobación de que las firmas públicas no exponen `raw<T>` ni
  `unsafe`.
- `scripts/verify.sh` ejecuta `pengu audit`, `pengu bindgen --check`, la
  comprobación de cobertura de bindings y, con `DISPLAY`, los contratos de
  runtime.
- README reescrito íntegramente en inglés, con ejemplos de uso con wrappers
  seguros y con bindings crudos, recomendación de usar los wrappers y guía de
  instalación en un proyecto nuevo con `pengu add`. Documenta que los wrappers
  funcionan en `kind = "pengu"` y que los bindings crudos requieren
  `kind = "cpp"`/`"hybrid"` porque `pengu audit` prohíbe `unsafe` en `pengu`.
- Versión del paquete `0.4.1`.

### Verificado

- `scripts/verify.sh` completo (formato, diagnósticos, auditoría, bindgen,
  cobertura de bindings, contratos, headless, graphics y contratos de runtime).
- `pengu audit --unsafe --json` ejecutado para inventariar los usos internos.
- `pengu add` probado en proyecto nuevo con `--version "^0.4.1"` y con
  `--name raylib` tras publicar la etiqueta.

## 0.4.0

### Cambios incompatibles

- Actualizados los upstreams vendorizados y regenerados los bindings con
  `pengu bindgen`:
  - raylib `6.5-dev`, commit `13c0b0b0` (checksum de árbol actualizado en
    `[binding.upstreams.raylib]`). Añade
    `CUBEMAP_LAYOUT_PANORAMA` y `rlGetPixelDataSize`; `rlgl.d.pengu` pasa a
    164 funciones.
  - raygui `5.1-dev`, commit `592ca127` (checksum actualizado en
    `[binding.upstreams.raygui]`). Incluye `DROPDOWN_MAX_HEIGHT`,
    `GuiMeasureText` y correcciones en `GuiTextBox` y `GuiScrollPanel`.
- Los guards de contexto ya no se pueden anidar: un segundo `FrameGuard`,
  `RenderTextureHandle.with`, `CameraRig.with`, `with_shader` o `with_font`
  simultáneo falla con un pánico antes de llamar a raylib. Los guards de modo
  exigen además que haya un frame activo.
- Cargar o restablecer un estilo de raygui (`load_style`, `load_style_default`,
  `load_style_from_memory`) mientras `with_font` está activo falla con un
  pánico, porque raygui descargaría la textura de la fuente prestada.
- `gen_image_perlin_noise` valida que `escala > 0`.

### Seguridad y correcciones

- Corregida la semántica de apertura/cierre de ventana y audio en el shim C:
  usan `atomic_bool` y `atomic_exchange`/`compare_exchange`, cierran solo si el
  recurso estaba abierto y no dejan flags obsoletos (`rp_window_close` tenía la
  condición invertida y `rp_audio_initialized` no era atómico).
- Añadidos guards atómicos en C para frame, modo de textura, modo 3D, shader y
  fuente GUI; los destructores solo restauran el estado que abrieron y
  `rp_window_close` limpia flags defensivamente.
- La lista de copias propias de música en memoria y el tooltip copiado se
  protegen con `pthread_mutex_t`; el shim enlaza `pthread`.
- `penguray` ya no importa `native/raygui.d`; la fuente GUI se instala y
  restaura exclusivamente a través del shim con control de contexto.
- Documentación actualizada: versiones/commits, límites de anidamiento,
  rechazo de estilos con `with_font` activo y validación de Perlin.

### Verificado

- `scripts/verify.sh` completo: formato, `pengu check`, contratos,
  `headless: ok` y `graphics: ok (21 frames)` con raylib `6.5-dev` y raygui
  `5.1-dev` compilados desde `vendor/`.
- `pengu bindgen --check` en los cinco `.d.pengu` generados y `pengu audit`
  (upstreams y hashes) sin errores.
- Pánico controlado al intentar abrir un segundo frame con el primero vivo,
  con cierre limpio de la ventana.
- `pengu add https://github.com/TuGatito/raylib-penguscript --version "^0.4.0"`
  en un proyecto nuevo, importación de `std/raylib_penguscript`, `pengu install
  --frozen`, `pengu audit`, compilación y ejecución.

## 0.3.0

### Cambios incompatibles

- Endurecimiento de la API extendida: los handles (`TextureHandle`,
  `ImageHandle`, `RenderTextureHandle`, `FontHandle`, `ShaderHandle`,
  `ModelHandle`, `SoundHandle`, `WaveHandle`, `MusicHandle`,
  `AudioStreamHandle`) y los guards (`FrameGuard`, etc.) tienen campos y
  constructores privados; los estados internos también son privados. Solo se
  crean desde fábricas validadas.
- Eliminados `.raw()` y las funciones que aceptaban structs nativos crudos en
  la API segura. Conversiones equivalentes usan handles: `texture_from_image`,
  `WaveHandle.to_sound`, `sound_from_wave`, etc. `gen_mesh_cube`/`model_from_mesh`
  se sustituyen por `model_from_cube(ventana, ancho, alto, fondo)`.
- Todas las fábricas GPU/audio reciben `ventana: Window` o
  `deviceo: AudioDevice` y guardan `shared<WindowState>`/`shared<AudioState>`;
  el recurso no puede sobrevivir a su contexto. `Window` y `AudioDevice` son
  instancias únicas (guard atómico C).
- Eliminados `begin_drawing`/`end_drawing`, `RenderTextureHandle.begin/end`,
  `CameraRig.begin_mode/end_mode` y los atajos de dibujo sin guarda. Se usan
  `Window.begin_frame()`/`FrameGuard`, `with_frame`, `RenderTextureHandle.with`,
  `CameraRig.with`, `with_shader` y `with_font`, todos RAII.
- Todas las operaciones de raygui reciben `ref<FrameGuard>` como primer
  argumento; `set_font`/`get_font` se sustituyen por `penguray::with_font`.
  `pengugui::load_style_from_memory` devuelve `bool` y rechaza buffers cortos
  o sin firma `rGS `.
- `ImageHandle.to_texture` desaparece; se usa
  `penguray::texture_from_image(ventana, imagen)`.

### Seguridad y correcciones

- Corregida la firma ABI de `rp_load_font_ex_utf8` (faltaba `len` explícito) y
  validados `fontSize`/longitud/codepoints en C.
- `TextInput`: buffer de capacidad fija tras `set`/`clear` (antes el vector
  reducía su tamaño lógico y raygui podía escribir fuera); `GuiValueBoxFloat`
  acotado en C a un temporal de 64 bytes con copia segura; NUL garantizado en
  todos los shims.
- `music_from_memory` conserva una copia propia del archivo en C (los
  decodificadores de raylib retienen punteros al búfer original) y el
  destructor la libera; `AudioStreamHandle.update` valida la longitud PCM exacta
  y `load_audio_stream` valida tasa, `sampleSize` (8/16/32) y canales (1..8).
- Validaciones de fábricas/mutadores: dimensiones `1..16384`, `checks_x/y > 0`,
  `factor` de ruido `0..1`, formato `1..25`, `fovy > 0`, proyección `0/1`,
  volúmenes/pitch/pan/seek/aspecto, rutas no vacías y longitudes de buffers.
- `set_tooltip` copia el texto en C para evitar el puntero colgante que raygui
  retenía; `load_style_from_memory` valida cabecera antes de cruzar a raygui.
- `rp_window_open`/`rp_window_close` y `rp_audio_open`/`rp_audio_close` usan
  flags atómicos para impedir dobles aperturas/cierres y permitir orden seguro
  de destrucción mediante los estados compartidos de recursos.
- Shim C con `_Static_assert` de ABI LP64 para las estructuras cruzadas.
- Higiene de `unsafe`: bloques reducidos a llamadas extern/raw/casts que los
  requieren; `is_pressed`/resultados y operaciones seguras ya no usan `unsafe`.

### Añadido

- `Window.with_frame`, `FrameGuard` con `clear_background`/`draw_text`/
  `draw_grid`, `penguray::draw_text_ex`, `with_shader`, `with_font`,
  `image_from_memory` y `model_from_cube`.
- `scripts/check-contracts.sh` (pruebas de compilación que deben fallar:
  constructores privados, ausencia de `.raw()`/`begin()` manual) integrado en
  `scripts/verify.sh`.
- `tests/graphics.pengu` prueba estilos inválidos, tooltip dinámico y
  `with_font`; `tests/headless.pengu` verifica que `TextInput` conserva
  capacidad tras `set`/`clear`.
- Documentación actualizada con ownership, contexto, hilos, errores, parsers
  nativos, ABI, verificación y límites.

## 0.2.0

### Cambios incompatibles

- Actualizado a PenguScript 0.4.0: las llamadas `extern` de los wrappers viven
  dentro de `unsafe`; la API pública de `penguray`, `pengugui` y
  `pengucam` no exige `unsafe` ni expone parámetros `raw<T>`.
- `penguray::load_font_ex(ruta, tamano, caracteres: string)` recibe los
  caracteres como texto UTF-8; `wave_from_memory(tipo, datos: string)` y
  `music_from_memory(tipo, datos: string)` derivan el tamaño del string;
  `AudioStreamHandle.update(datos: string, frames)` valida sus argumentos y
  `pengugui::load_style_from_memory(datos: string)` hace lo mismo.
- `pengugui::TextInput` valida `max_len > 0` y que el texto inicial y `set`
  quepan en el límite (incluido el NUL).

### Añadido

- Fuentes de raylib `6.5-dev` (commit `881c79bf`) y raygui `5.0` (commit
  `020a61be`) vendorizadas en `vendor/`, compiladas mediante
  `[native].c_sources`; se eliminan `native/lib/`, los enlaces locales y
  `scripts/setup-linux.sh`.
- Metadatos `[binding.upstreams.raylib]`, `[binding.upstreams.raygui]`,
  `[binding.generated]` y `pengu.lock`; `pengu audit` verifica árboles
  vendorizados y hashes.
- Shim C `native/src/raylib_pengu_extra.c` y `native/raylib_pengu_extra.d.pengu`
  para operaciones con buffers internos y controles de texto de raygui.
- Atajos seguros de dibujo en `penguray`: `clear_background`, `draw_text`,
  `draw_text_ex`, `draw_grid`, `gen_mesh_cube`, `begin_shader_mode` y
  `end_shader_mode`.
- Ejemplos y tests adaptados a la API segura de PenguScript 0.4.0; README y
  guías actualizados para usar el paquete vendorizado y `pengu add`.

### Verificado

- `pengu check` sin diagnósticos en `src/`, `examples/` y `tests/`.
- `pengu run tests/headless.pengu` → `headless: ok`.
- `pengu run tests/graphics.pengu` → `graphics: ok (21 frames)`.
- `pengu audit` comprueba lock, ambos upstreams vendorizados y los cinco
  `.d.pengu` generados.
- `pengu add` e importación desde un proyecto nuevo (ver README).

## No publicado (0.1.x)

### Añadido

- Fase 0 de la capa extendida `penguray`: prueba de concepto de recursos con
  ciclo de vida automático. `Window`, `TextureHandle` y `FontHandle` guardan su
  estado tras `shared`; las copias comparten el recurso y el último wrapper vivo
  lo libera.
- Fase 1: wrappers de recursos de raylib con liberación automática:
  `ImageHandle`, `RenderTextureHandle`, `ShaderHandle`, `ModelHandle`,
  `WaveHandle`, `SoundHandle`, `MusicHandle` y `AudioStreamHandle`, además de
  `AudioDevice` para el ciclo de vida del dispositivo de audio.
- `TextureHandle` y `FontHandle` ampliados con dimensiones, validez, medición de
  texto, dibujo y acceso crudo. Las fábricas `load_*`, `texture_from_image`,
  `render_texture`, `gen_image_*`, `default_font`, `model_from_mesh` y
  `sound_from_wave` cubren los casos habituales.
- `examples/phase1.pengu`: imagen generada, textura, render texture con bloque
  `with`, fuente, shader desde memoria, modelo 3D, stream de audio y captura.
  Verifica que todos los recursos se descargan una sola vez y en orden.
- `TextureHandle.raw()`/`FontHandle.raw()` como escape hatch a la API cruda, y
  `default_font()` para la fuente por defecto, que no se descarga.
- Fase 2: capa `pengugui` sobre raygui. `TextInput` encapsula un
  `ffi::CString` y su capacidad, con `textbox`, `textbox_readonly`,
  `value_box_float`, `input_box`, `text`, `set`, `clear`, `len`, `capacity`,
  `max_len` e `is_empty`.
- Funciones de raygui que aceptan `mut` en vez de punteros crudos para
  `toggle`, `checkbox`, `combo_box`, `value_box`, `spinner`, `slider`,
  `slider_bar`, `list_view`, `tab_bar`, `message_box`, `color_picker`,
  `color_panel`, `color_bar_alpha`, `color_bar_hue`, `color_picker_hsv` y
  `color_panel_hsv`.
- Ayudas tipadas de estilo (`set_control_style`, `get_control_style`,
  `set_default_style`, `get_default_style`, estado, alpha, fuente, tooltip y
  carga de estilos), iconos (`icon_text`, `draw_icon`, `set_icon_scale`) y
  resultados (`RESULT_*`, `is_pressed`, `is_changed`, `is_tab_close`).
- `examples/phase2.pengu`: panel con botón, checkbox, toggle, slider, barra de
  progreso, value box, spinner, `TextInput`, selector de color, value box float
  e icono; además prueba `set`/`clear`/`len` del buffer fuera de la ventana.
- Fase 3: capa `pengucam` con `CameraRig`, una cámara 3D por valor. Expone
  `camera`/`camera_look_at`, acceso y edición de campos, `forward`,
  `up_vector`, `right`, `move_forward`, `move_up`, `move_right`,
  `move_to_target`, `yaw`, `pitch`, `roll`, `view_matrix`,
  `projection_matrix`, `begin_mode`, `end_mode` y `with`.
- `examples/phase3.pengu`: mueve y rota una cámara alrededor de un cubo,
  imprime ejes y matrices, y demuestra que copiar una `CameraRig` no modifica
  la original.
- Fase 4: `examples/showcase.pengu`, demo integrada con ventana, cámara, cubo,
  rejilla, imagen generada, textura, render texture, fuente, `TextInput`,
  checkbox, slider, barra de progreso, botón de reinicio, icono y captura
  automática. Se cierra sola a los 240 frames.
- `tests/headless.pengu`: pruebas de `TextInput`, resultados de raygui y
  `CameraRig` sin abrir ventana.
- `tests/graphics.pengu`: valida imagen, textura, render texture, fuente y
  modelo, dibuja durante 20 frames y cierra la ventana.
- `scripts/verify.sh`: ejecuta formato, diagnósticos y tests; los gráficos solo
  con `DISPLAY` y se pueden omitir con `PENGU_SKIP_GRAPHICS=1`.
- `docs/penguray.md`, `docs/pengugui.md`, `docs/pengucam.md` y
  `docs/verificacion.md`, enlazados desde el README.

### Verificado

- `pengu run examples/phase1.pengu` abre la ventana, compila el shader, dibuja
  la escena y cierra liberando textura, render texture, shader, modelo, stream
  de audio y ventana.
- Prueba temporal con un WAV y una fuente del sistema: `load_font`,
  `load_wave`, `load_sound`, `wave.to_sound()` y `load_music` funcionan y sus
  recursos se liberan al salir.
- `pengu run examples/phase2.pengu` dibuja y cierra correctamente; la captura
  `/tmp/pengu-raylib-phase2.png` muestra los controles, el color picker y el
  icono. La prueba de buffer imprime `'hola' len=4 max=16`, luego vacío.
- `pengu run examples/phase3.pengu` dibuja el cubo y la rejilla, imprime la
  cámara original y la copia modificada, y cierra sin errores; la captura
  `/tmp/pengu-raylib-phase3.png` muestra la cámara orbitando el cubo.
- `pengu run tests/headless.pengu` termina con `headless: ok`.
- `pengu run tests/graphics.pengu` termina con `graphics: ok (21 frames)` y
  libera modelo, render texture, texturas y ventana.
- `pengu run examples/showcase.pengu` termina con `showcase: 241 frames`; la
  captura `/tmp/pengu-raylib-showcase.png` muestra la escena 3D, la textura, la
  render texture y el panel completo de raygui.
- `scripts/verify.sh` encadena formato, `pengu check`, tests headless y, con
  `DISPLAY`, tests gráficos.

### Notas

- Los nombres `TextureHandle`, `ImageHandle`, etc. son provisionales. El
  compilador actual reduce los tipos cualificados a su nombre simple, así que un
  wrapper local llamado `Texture` o `Font` taparía al tipo crudo homónimo.
- La capa es aditiva: `native/*.d.pengu` y los ejemplos existentes no cambian.
- `model_from_mesh` toma posesión de la malla; `sound_from_wave` no toma
  posesión de la onda. La fuente por defecto y el shader por defecto de raylib
  no se descargan desde los wrappers.
- `TextInput.textbox` copia el buffer al local mutable que exige la firma C y
  lo vuelve a guardar después; `max_len` incluye el terminador NUL. Los
  controles con `mut` crean el puntero crudo solo durante la llamada.
- `pengugui` no reexporta los enums de raygui: para estilos tipados hay que
  invocar también `native/raygui.d` y usar `raygui::GuiControl`,
  `GuiDefaultProperty`, etc.
- La cámara se llama `CameraRig` y no `Camera` porque el compilador reduce los
  tipos importados cualificados a su nombre simple y `Camera` choca con el
  alias `Camera = Camera3D` de raylib. `CameraRig` es un valor copiable;
  `with`/`begin_mode`/`end_mode` delegan en `BeginMode3D` y no capturan la
  cámara.

## 0.1.0

Primera versión de los enlaces crudos de raylib para PenguScript. Todavía no
hay envoltorio idiomático: se expone la API de C tal cual.

### Añadido

- Enlaces generados con `pengu bindgen` para raylib `6.5-dev` (commit
  `881c79bf`): `raylib` (620 funciones), `raymath` (146), `rcamera` (12),
  `rlgl` (163) y `raygui` (61), con sus enums, records, alias, callbacks y
  constantes.
- `pengu.toml` con las bibliotecas estáticas `libraylib.a` y `libraygui.a` y
  los enlaces de OpenGL/X11.
- `src/lib.pengu` para invocar los cinco reinos desde otro módulo.
- `examples/smoke.pengu` (versión, color, raymath, rlgl y rcamera sin ventana)
  y `examples/window.pengu` (ventana real con texto y controles de raygui).
- `scripts/setup-linux.sh`: construye las bibliotecas si faltan y crea en
  `native/lib/linker` los enlaces `lib*.so` a partir de los `.so.N` del
  sistema, para enlazar sin paquetes `-devel`.
- `native/src/raygui_impl.c` con `RAYGUI_IMPLEMENTATION` para producir
  `libraygui.a`.
- Documentación de las órdenes de regeneración de los cinco módulos, incluido
  `--include raylib.h` para `rcamera.h` y `raygui.h`.

### Verificado

- Los cinco archivos comprometidos se reproducen byte a byte con el bindgen
  actual.
- `pengu check` y `pengu run examples/smoke.pengu` funcionan; la ventana de
  `examples/window.pengu` renderiza raylib y raygui y se cierra limpiamente.
