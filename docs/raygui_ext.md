# `raygui_ext`: controles y buffers

`src/raygui_ext.pengu` es una capa experimental y aditiva sobre
`native/raygui.d.pengu`. Su objetivo es quitar de encima las partes más
repetitivas de raygui:

- Buffers `char*` gestionados por `TextInput`.
- Controles que reciben un puntero para devolver un valor, expuestos con `mut`.
- Resultados de raygui como bits con nombres.
- Estilos, iconos y estados tipados.

Los bindings crudos siguen intactos: cualquier `Gui*` que no esté envuelto se
puede llamar directamente.

## Importar

~~~pengu
invoke "std/io"
invoke "../native/raylib.d" as rl
invoke "../native/raygui.d" as gui
invoke "../src/raygui_ext"
~~~

`gui` solo hace falta para los enums de estilos e iconos. `raygui_ext` no
reexporta `GuiControl`, `GuiDefaultProperty`, etc.

## `TextInput`

`TextInput` encapsula un `ffi::CString` y el tamaño máximo, incluido el
terminador NUL. Se crea con la factory porque los valores por defecto de un
constructor no se aplican:

~~~pengu
mut nombre = raygui_ext::text_input("PenguScript", 128)
~~~

Métodos:

| Método | Descripción |
|--------|-------------|
| `text() -> string` | Contenido actual |
| `mut set(texto)` | Reemplaza el contenido |
| `mut clear()` | Vacía el buffer |
| `len() -> size_t` | Longitud actual |
| `capacity() -> size_t` | Capacidad del `CString` |
| `max_len() -> int` | Límite configurado |
| `is_empty() -> bool` | `len() == 0` |
| `mut textbox(bounds, edit_mode = true) -> int` | `GuiTextBox` |
| `mut textbox_readonly(bounds) -> int` | `GuiTextBox` sin edición |
| `mut value_box_float(bounds, texto, mut valor, edit_mode = true) -> int` | `GuiValueBoxFloat` |
| `mut input_box(bounds, titulo, mensaje, texto_boton, mut boton, mut ver_secreto) -> int` | `GuiTextInputBox` |

`textbox` copia el buffer a un local mutable, llama a raygui y vuelve a guardar
el resultado. `max_len` debe incluir el NUL; `text_input("x", 16)` admite hasta
15 caracteres visibles.

## Resultados

Raygui devuelve un entero con bits. La capa ofrece:

| Constante | Valor | Significado |
|-----------|------:|-------------|
| `RESULT_NONE` | 0 | Sin cambio |
| `RESULT_PRESSED` | 1 | Pulsado |
| `RESULT_CHANGED` | 2 | Valor cambiado |
| `RESULT_TAB_CLOSE` | 4 | Pestaña cerrada |

Y los predicados `is_pressed(resultado)`, `is_changed(resultado)` e
`is_tab_close(resultado)`.

~~~pengu
if raygui_ext::is_changed(raygui_ext::checkbox(rect, "Activo", mut activo))
  io::println("activo: #{activo}")
~~~

Un resultado puede combinar bits; `is_changed(6)` es verdadero.

## Controles con `mut`

Estas funciones reciben la variable del llamador con `mut` y actualizan su
valor. No hay que crear punteros ni envolver nada en `unsafe`:

| Control | Firma abreviada |
|---------|-----------------|
| `toggle` | `(bounds, texto, mut activo: bool) -> int` |
| `checkbox` | `(bounds, texto, mut marcado: bool) -> int` |
| `combo_box` | `(bounds, texto, mut activo: int) -> int` |
| `value_box` | `(bounds, texto, mut valor: int, min, max, edit_mode = false) -> int` |
| `spinner` | `(bounds, texto, mut valor: int, min, max, edit_mode = false) -> int` |
| `slider` | `(bounds, izq, der, mut valor: float, min, max) -> int` |
| `slider_bar` | `(bounds, izq, der, mut valor: float, min, max) -> int` |
| `list_view` | `(bounds, texto, mut scroll: int, mut activo: int) -> int` |
| `tab_bar` | `(bounds, texto, mut scroll: int, mut activo: int) -> int` |
| `message_box` | `(bounds, titulo, mensaje, botones, mut boton: int) -> int` |
| `color_picker` / `color_panel` | `(bounds, texto, mut color: Color) -> int` |
| `color_bar_alpha` / `color_bar_hue` | `(bounds, texto, mut valor: float) -> int` |
| `color_picker_hsv` / `color_panel_hsv` | `(bounds, texto, mut color: Vector3) -> int` |

El resto son funciones de dibujo sin estado:

`label`, `button`, `label_button`, `progress_bar`, `status_bar`, `panel`,
`group_box`, `line`, `window_box` y `dummy_rec`.

`progress_bar` recibe el valor por copia; no modifica ninguna variable.

## Estilos e iconos

| Grupo | Funciones |
|-------|-----------|
| Estilo por control | `set_control_style(control, property, valor)`, `get_control_style(control, property)` |
| Estilo por defecto | `set_default_style(property, valor)`, `get_default_style(property)` |
| Estado global | `set_alpha`, `set_state`, `get_state`, `enable`, `disable`, `lock`, `unlock`, `is_locked` |
| Fuente | `set_font(fuente)`, `get_font()` |
| Tooltip | `set_tooltip(texto)`, `enable_tooltip`, `disable_tooltip` |
| Iconos | `set_icon_scale(escala)`, `icon_text(icono, texto)`, `draw_icon(icono, x, y, tamano_pixel, color)` |
| Texto | `get_text_width(texto) -> int` |
| Estilos completos | `load_style(ruta)`, `load_style_default()`, `load_style_from_memory(datos, tamano)` |

`set_control_style` y `set_default_style` hacen el cast del enum a `int` dentro
de `unsafe`; el llamador no lo necesita.

~~~pengu
raygui_ext::set_default_style(gui::GuiDefaultProperty::TEXT_SIZE, 18)
raygui_ext::set_default_style(gui::GuiDefaultProperty::TEXT_SPACING, 1)
raygui_ext::draw_icon(gui::GuiIconName::ICON_INFO, 20, 20, 2, rl::BLUE)
~~~

## Ejemplo

~~~pengu
invoke "std/io"
invoke "../native/raylib.d" as rl
invoke "../native/raygui.d" as gui
invoke "../src/raylib_ext"
invoke "../src/raygui_ext"

main = -> void
  ventana = raylib_ext::Window(640, 360, "raygui_ext")
  mut activo = true
  mut volumen = float::from(0.5)
  mut nombre = raygui_ext::text_input("PenguScript", 64)

  raygui_ext::set_default_style(gui::GuiDefaultProperty::TEXT_SIZE, 18)

  while not ventana.should_close()
    ventana.begin_drawing()
    ventana.clear_background(rl::RAYWHITE)

    raygui_ext::panel(
      rl::Rectangle(float::from(20.0), float::from(20.0), float::from(300.0), float::from(220.0)),
      "Controles"
    )
    raygui_ext::checkbox(
      rl::Rectangle(float::from(40.0), float::from(60.0), float::from(24.0), float::from(24.0)),
      "Activo",
      mut activo
    )
    raygui_ext::slider(
      rl::Rectangle(float::from(40.0), float::from(100.0), float::from(240.0), float::from(24.0)),
      "0", "1", mut volumen, float::from(0.0), float::from(1.0)
    )
    nombre.textbox(
      rl::Rectangle(float::from(40.0), float::from(140.0), float::from(240.0), float::from(32.0))
    )

    ventana.end_drawing()

  io::println("nombre: #{nombre.text()} / activo: #{activo} / volumen: #{volumen}")
~~~

## Límites conocidos

- No hay clases para cada control: son funciones y un `TextInput` con estado.
- Los valores por defecto de constructores no se aplican; usa `text_input`.
- Los nombres de los controles siguen la API de raygui, en minúsculas y con
  guiones bajos (`value_box_float`, `color_picker_hsv`).
- `raygui_ext` no reexporta enums. Invoca `native/raygui.d` con un alias para
  estilos, iconos y estados.
