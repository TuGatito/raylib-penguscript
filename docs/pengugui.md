<div align="center">

[← Documentación](README.md) · [README principal](../README.md) · [pengucam →](pengucam.md)

</div>

# `pengugui`: controles, buffers y estado con `FrameGuard`

> **Módulo:** `src/pengugui.pengu` · **Requiere `ref<FrameGuard>`:** Sí · **Requiere `unsafe`:** No

`src/pengugui.pengu` envuelve raygui sobre `native/raygui.d.pengu` y
`native/raylib_pengu_extra.d.pengu`. Todas las funciones que dibujan, leen
estado global o modifican raygui reciben `marco: ref<penguray::FrameGuard>`
como primer argumento: no se puede llamar a raygui fuera de un frame activo ni
desde un hilo sin acceso a la ventana. La API pública no expone `raw<T>`, no
exige `unsafe` y no tiene `set_font`/`get_font` que devuelvan fuentes crudas.

## Contenido

- [Importar](#importar)
- [`TextInput`](#textinput)
- [Resultados](#resultados)
- [Controles](#controles)
- [Estilos, iconos, tooltip y fuente](#estilos-iconos-tooltip-y-fuente)
- [Hilos y estado global](#hilos-y-estado-global)

---

## Importar

```pengu
invoke "std/io"
invoke "../native/raylib.d" as rl
invoke "../native/raygui.d" as gui
invoke "../src/penguray"
invoke "../src/pengugui"
```

> [!NOTE]
> `gui` solo hace falta para enums (`GuiDefaultProperty`, `GuiIconName`, etc.);
> `pengugui` no los reexporta.

## `TextInput`

`TextInput` guarda un `ffi::CString` con capacidad fija `max_len` (incluido el
NUL) y se crea con la fábrica `text_input(texto = "", max_len = 256)` porque
el constructor es privado. Valida `max_len > 0` y que el texto inicial quepa
en `max_len - 1` bytes.

Métodos seguros sin frame: `text()`, `mut set(texto)`, `mut clear()`, `len()`,
`capacity()`, `max_len()`, `is_empty()`. `set` y `clear` reconstruyen un
`CString` con la misma capacidad para que raygui nunca escriba más allá del
tamaño lógico del vector; `capacity()` se mantiene >= `max_len` tras
`set`/`clear`.

Métodos que requieren `ref<FrameGuard>`:

```pengu
mut nombre = pengugui::text_input("PenguScript", 128)
marco = ventana.begin_frame()
if nombre.textbox(ref(marco), rl::Rectangle(
  float::from(20.0), float::from(20.0), float::from(280.0), float::from(32.0)
)) == pengugui::RESULT_CHANGED
  io::println("texto: #{nombre.text()}")
```

| Método | Efecto |
| :--- | :--- |
| `textbox(ref<marco>, bounds, edit_mode = true) -> int` | `GuiTextBox` acotado por `max_len` |
| `textbox_readonly(ref<marco>, bounds) -> int` | `GuiTextBox` sin edición |
| `value_box_float(ref<marco>, bounds, texto, mut valor, edit_mode = true) -> int` | `GuiValueBoxFloat` con temporal C acotado |
| `input_box(ref<marco>, bounds, titulo, mensaje, btn, mut boton, mut ver_secreto) -> int` | `GuiTextInputBox` con NUL garantizado |

> [!TIP]
> Los shims C (`rp_gui_text_box`, `rp_gui_value_box_float`,
> `rp_gui_text_input_box`) garantizan el terminador NUL y, en
> `value_box_float`, copian el valor actual a un temporal de 64 bytes (raygui
> escribe hasta 32 caracteres) y copian el resultado de vuelta sin superar
> `max_len`. Nunca se pasa a raygui un buffer con `max_len` menor que su tamaño
> real.

## Resultados

| Constante | Valor | Predicado puro (sin frame ni `unsafe`) |
| :--- | :---: | :--- |
| `RESULT_NONE` | `0` | — |
| `RESULT_PRESSED` | `1` | `is_pressed` |
| `RESULT_CHANGED` | `2` | `is_changed` |
| `RESULT_TAB_CLOSE` | `4` | `is_tab_close` |

Un resultado puede combinar bits.

## Controles

Todas estas funciones reciben `ref<FrameGuard>` como primer argumento y
devuelven `int`:

- **Básicos:** `label(bounds, texto)`, `button`, `label_button`,
  `toggle(bounds, texto, mut activo: bool)`, `checkbox(bounds, texto, mut marcado: bool)`
- **Selección y entrada numérica:** `combo_box(bounds, texto, mut activo: int)`,
  `value_box(bounds, texto, mut valor: int, minimo, maximo, edit_mode = false)`,
  `spinner`, `slider(bounds, izq, der, mut valor: float, minimo, maximo)`,
  `slider_bar`, `progress_bar` (valor por copia),
  `dropdown_box(bounds, texto, mut activo, edicion = false)` y
  `toggle_group(bounds, texto, mut activo)` envuelven los desplegables y grupos
  de botones de raygui
- **Contenedores y vistas:** `status_bar`, `panel`, `group_box`, `line`,
  `window_box`, `scroll_panel(bounds, texto, contenido, mut scroll, mut vista)`
  devuelve el estado de interacción y actualiza el desplazamiento y el
  rectángulo visible, `dummy_rec`, `list_view(bounds, texto, mut scroll: int, mut activo: int)`,
  `tab_bar`, `message_box(bounds, titulo, mensaje, botones, mut boton: int)`
- **Color:** `color_picker(bounds, texto, mut color: Color)`, `color_panel`,
  `color_bar_alpha(bounds, texto, mut alpha: float)`, `color_bar_hue`,
  `color_picker_hsv(bounds, texto, mut color: Vector3)`, `color_panel_hsv`

Los parámetros `mut` se exponen como `ref<T>` mutable sin que el llamador
escriba `raw<T>` ni `unsafe`.

## Estilos, iconos, tooltip y fuente

Con `ref<FrameGuard>` como primer argumento:

| Grupo | Funciones |
| :--- | :--- |
| Estilo por control | `set_control_style(control, property, valor)`, `get_control_style(control, property)` |
| Estilo por defecto | `set_default_style(property, valor)`, `get_default_style(property)` |
| Estado global | `set_alpha` (0..1), `set_state`, `get_state`, `enable`, `disable`, `lock`, `unlock`, `is_locked` |
| Tooltip | `set_tooltip(texto)`, `enable_tooltip()`, `disable_tooltip()` |
| Iconos | `set_icon_scale(escala > 0)`, `icon_text(icono, texto)`, `draw_icon(icono, x, y, tamano_pixel > 0, color)` |
| Texto | `get_text_width(texto) -> int` |
| Estilos | `load_style(ruta) -> bool`, `load_style_default()`, `load_style_from_memory(datos: string) -> bool` |

`dropdown_box(ref<marco>, bounds, texto, mut activo, edit_mode = false)` y
`scroll_panel(ref<marco>, bounds, texto, contenido, mut scroll, mut view)`
envuelven `GuiDropdownBox` y `GuiScrollPanel` actualizando sus parámetros
mutables por referencia.

`set_tooltip` no guarda el puntero temporal del string: el shim C
`rp_gui_set_tooltip` copia el texto a memoria propia y libera la copia anterior,
porque raygui retiene el puntero hasta el siguiente tooltip.

Para usar una fuente de `penguray` durante un callback de raygui se usa
`penguray::with_font(ref<marco>, fuente, dibujar)`, definido en
`penguray`, que mantiene vivo el `FontHandle` y restaura la fuente por
defecto al salir. `pengugui` ya no acepta `rl::Font` crudo ni expone
`get_font()`. Mientras la guarda de fuente está activa, `load_style`,
`load_style_default` y `load_style_from_memory` fallan con un pánico antes de
llamar a raygui: cargar un estilo descargaría la textura de la fuente prestada
y la guarda asumiría que sigue viva. El shim C también impide anidar guards de
fuente.

> [!WARNING]
> `load_style` y `load_style_from_memory` validan el estilo en el shim C antes
> de aplicar propiedades: firma, versión, número de propiedades, longitud,
> `controlId` en `0..15`, `propertyId` en `0..23` y ausencia de secciones de
> fuente personalizada. Las propiedades se aplican directamente con
> `GuiSetStyle` validadas, sin pasar por el parser nativo de raygui (que en 5.1
> no comprueba límites). Los estilos con fuente personalizada se rechazan
> (`false`); para fuentes se usa `penguray::with_font`. Un búfer o archivo
> inválido devuelve `false`; solo se lanza un pánico si la carga se prohíbe
> porque `with_font` está activo. El shim C distingue `1` (cargado), `0`
> (inválido/no soportado) y `-1` (prohibido con `with_font` activo).

## Hilos y estado global

raygui mantiene estado global (estilo, tooltip, fuente, estado de controles).
Todas sus funciones de esta capa exigen `ref<FrameGuard>`, un préstamo temporal
que solo puede existir mientras se ejecuta un frame en el hilo propietario de
la ventana; no se puede capturar ni enviar a otro hilo. `TextInput` en sí es un
buffer de datos puro: `text`/`set`/`clear`/`len`/`capacity`/`max_len`/
`is_empty` no tocan raygui y son seguros fuera de un frame; sus métodos
`textbox`/`value_box_float`/`input_box` exigen el `FrameGuard` en el momento de
dibujar.

---

<div align="center">

[← penguray](penguray.md) · [Índice de docs](README.md) · [pengucam →](pengucam.md)

</div>
