# `pengulights`: luces para shaders estilo `rlights.h`

`src/pengulights.pengu` ofrece un estado seguro y reutilizable para las
uniformes `lights[%i].*` que usan los ejemplos de raylib. No necesita `unsafe`
ni expone `raw<T>`: los uniforms se escriben con `ShaderHandle`.

## Importar

~~~pengu
invoke "../native/raylib.d" as rl
invoke "../src/penguray"
invoke "../src/pengulights"
invoke "../src/pengucam"
~~~

## Uso

~~~pengu
shader = penguray::load_shader(ventana, "resources/shaders/glsl330/lighting.vs", "resources/shaders/glsl330/lighting.fs")
luz = pengulights::create_light(0, pengulights::LIGHT_DIRECTIONAL, rl::Vector3(float::from(0.0), float::from(0.0), float::from(0.0)), rl::Vector3(float::from(0.0), float::from(0.0), float::from(-1.0)), rl::WHITE, shader)

luz.enabled = true
luz.position = rl::Vector3(float::from(2.0), float::from(4.0), float::from(2.0))
pengulights::update_light(shader, luz)
~~~

## API

- `MAX_LIGHTS = 4`, `LIGHT_DIRECTIONAL = 0`, `LIGHT_POINT = 1`, `LIGHT_SPOT = 2`.
- `Light`: campos mutables `enabled`, `kind`, `position`, `target`, `color`,
  `intensity` y los índices de uniform `enabled_loc`, `type_loc`,
  `position_loc`, `target_loc`, `color_loc`, `intensity_loc`.
- `create_light(slot, kind, position, target, color, shader) -> Light` crea
  una luz con intensidad `1.0` y publica sus valores.
- `create_light_with_intensity(slot, kind, position, target, color, intensidad, shader) -> Light`.
- `update_light(shader, light)`: publica `enabled` y `type` como enteros,
  `position`/`target` como vectores 3, `color` normalizado como vector 4 e
  `intensity` como flotante. Los uniforms inexistentes se omiten.

Los shaders que usan structs de luces pueden declarar `lights[4]` con los
campos `enabled`, `type`, `position`, `target`, `color` e `intensity`; el
índice `slot` debe ser menor que `MAX_LIGHTS`.
