<div align="center">

<img src="docs/assets/logo.png" alt="raylib-penguscript logo" width="160" />

# raylib-penguscript

**Safe, RAII-based [raylib](https://www.raylib.com/) & [raygui](https://github.com/raysan5/raygui) bindings and wrappers for [PenguScript](https://github.com/TuGatito/PenguScript).**

[![License: Zlib](https://img.shields.io/badge/license-Zlib-blue.svg)](LICENSE)
[![PenguScript](https://img.shields.io/badge/PenguScript-0.4.0%2B-6f42c1.svg)](https://github.com/TuGatito/PenguScript)
[![raylib](https://img.shields.io/badge/raylib-6.5--dev-00a86b.svg)](https://www.raylib.com/)
[![raygui](https://img.shields.io/badge/raygui-5.1--dev-ff6b35.svg)](https://github.com/raysan5/raygui)
[![Docs](https://img.shields.io/badge/docs-Spanish%20guides-0ea5e9.svg)](docs/README.md)

[Modules](#modules-and-api-layers) ·
[Quick Start](#quick-start-with-safe-wrappers) ·
[Platforms](#supported-platforms) ·
[Safety Model](#safety-model) ·
[Documentation](#documentation) ·
[Verification](#development-and-verification)

</div>

---

Official [raylib](https://www.raylib.com/) bindings for
[PenguScript](https://github.com/TuGatito/PenguScript), generated with
`pengu bindgen` and complemented by a safe, RAII-based wrapper layer for
windows, images, meshes, materials, models, textures, audio, callbacks,
cameras, math, and raygui controls.

> [!IMPORTANT]
> **Use the safe wrappers whenever possible.** They keep `raw<T>` and `unsafe`
> out of your application code, manage native resources automatically, validate
> arguments, and enforce rendering/audio context and thread rules. Use the raw
> bindings only when you need an advanced raylib function that is not wrapped
> yet, and keep those calls inside a small, explicit `unsafe` boundary.

## Table of Contents

- [Modules and API layers](#modules-and-api-layers)
- [Requirements](#requirements)
- [Supported platforms](#supported-platforms)
- [Adding to a new project](#adding-to-a-new-project)
- [Quick start with safe wrappers](#quick-start-with-safe-wrappers)
- [Safe game helpers](#safe-game-helpers)
- [Using the raw bindings](#using-the-raw-bindings)
- [Safe wrappers vs raw bindings](#safe-wrappers-vs-raw-bindings)
- [Safety model](#safety-model)
- [Documentation](#documentation)
- [Development and verification](#development-and-verification)
- [Regenerating the bindings](#regenerating-the-bindings)
- [Project structure](#project-structure)
- [License](#license)

---

## Modules and API layers

| Module | Header | Functions | Binding file |
| :--- | :--- | ---: | :--- |
| `raylib` | `raylib.h` | 620 | `native/raylib.d.pengu` |
| `raymath` | `raymath.h` | 146 | `native/raymath.d.pengu` |
| `rcamera` | `rcamera.h` | 12 | `native/rcamera.d.pengu` |
| `rlgl` | `rlgl.h` | 164 | `native/rlgl.d.pengu` |
| `raygui` | `raygui.h` | 61 | `native/raygui.d.pengu` |

The package has two layers:

1. **Raw bindings (`native/*.d.pengu`)** — a direct translation of the C API.
   They preserve C names and types, expose `raw<T>` where C uses pointers, and
   require `unsafe` for every `extern` call. Callbacks and buffers are
   intentionally low-level.
2. **Safe wrappers (`src/penguray.pengu`, `src/pengugui.pengu`,
   `src/pengucam.pengu`, `src/pengumath.pengu`)** — recommended API:
   - `src/penguray.pengu`: single `Window` and `AudioDevice`, automatically
     released resources tied to their context, validated factories, RAII guards
     (`FrameGuard`, `with_frame`, `with_shader`, `with_font`, ...), transactional
     image mutation, mesh/material/model handles, and safe C callbacks.
   - `src/pengugui.pengu`: bounded `TextInput`, controls with `mut`
     parameters, styles, icons, and copied tooltips. Every GUI operation requires
     a `ref<FrameGuard>`.
   - `src/pengucam.pengu`: `CameraRig`, a value-type camera with a RAII 3D
     mode guard (`with`).
   - `src/pengumath.pengu`: safe value-based wrappers for all 146 `raymath`
     functions, including value-returning forms for the three pointer-output
     helpers.

The public wrapper API exposes no `raw<T>`, requires no `unsafe`, has no
`.raw()` escape hatch, and only creates resources through validated factories.

> [!NOTE]
> Since **0.6.0** the safe public modules are named `penguray`, `pengugui`,
> `pengucam` and `pengumath` (previously `raylib_ext`, `raygui_ext`,
> `rcamera_ext` and `raymath_ext`). Update `invoke` paths accordingly. The
> package name remains `raylib-penguscript`, so the default dependency alias is
> still `raylib_penguscript` (or whatever you chose with `--name`).

---

## Requirements

- PenguScript **0.4.0 or newer** with per-platform `[native.*]` layers (`defines`,
  `cflags`, `objc_sources`, `frameworks`, `link_args`) and `--target-os`/
  `--target-arch` for native cross-builds.
- A C++20 compiler; on Linux, OpenGL/X11 development headers.
- Windows x64 cross-builds: MinGW-w64 (`x86_64-w64-mingw32-g++`/`gcc` and `ar`).
- macOS: Xcode Command Line Tools/clang (Objective-C/Cocoa).
- Emscripten 4.0+ (`em++`/`emcc`) and Node.js for the `.cjs` headless output.
- Android: NDK r29+ and, for APKs, Android SDK `build-tools` + `platform` +
  JDK (`keytool`/`apksigner`) and `zip`.
- `clang` only if you want to regenerate the bindings.
- raylib `6.5-dev` (commit `13c0b0b0`) and raygui `5.1-dev` (commit `592ca127`)
  are vendored in `vendor/` and compiled from source through
  `[native.<os>].c_sources`. No `.a` files or setup scripts are required.

---

## Supported platforms

| Platform | Build command | Status |
| :--- | :--- | :--- |
| **Linux x64 X11 (GLFW)** | `pengu build app.pengu --release` | Verified (primary, Xvfb CI) |
| **Windows x64 (MinGW-w64)** | `pengu build app.pengu --target-os windows` | Native layers/frameworks configured; runtime not verified yet |
| **macOS x64/arm64 (Cocoa)** | `pengu build app.pengu --target-os macos` (or native host) | Objective-C/frameworks configured; runtime not verified yet |
| **Emscripten / WebAssembly** | `pengu build app.pengu --platform emscripten` | Builds `.cjs`/`.wasm` + `.html`; Node headless tests pass, browser GPU runtime not verified |
| **Android (`arm64-v8a`, `armeabi-v7a`, `x86_64`, `x86`)** | `pengu build app.pengu --platform android` | NativeActivity APK builds; device/emulator runtime not verified |

Android APK packaging is configured in `pengu.toml`:

```toml
[android]
package = "apk"
application_id = "org.example.raylibapp"
label = "Raylib App"
orientation = "landscape"
```

Run `pengu run app.pengu --platform android --device <serial>` to install and
launch the APK. For WebAssembly, pass `--out build/app.html` for a browser shell,
or use the default `.cjs` + `.wasm` with Node. The Emscripten layer enables
GLFW and `ASYNCIFY`, so the normal blocking `while not window.should_close()`
loop works in the browser.

---

## Adding to a new project

Create a project and add the package from GitHub:

```sh
pengu new app
cd app
pengu add https://github.com/TuGatito/raylib-penguscript --version "^0.8.0"
pengu install --frozen
pengu audit
```

The default dependency alias is `raylib_penguscript`, so the installed imports
are:

```pengu
invoke "raylib_penguscript/native/raylib.d" as rl
invoke "raylib_penguscript/src/penguray"
invoke "raylib_penguscript/src/pengugui"
invoke "raylib_penguscript/src/pengucam"
invoke "raylib_penguscript/src/pengumath"
```

You can choose a shorter alias with `--name`:

```sh
pengu add https://github.com/TuGatito/raylib-penguscript --name raylib --version "^0.8.0"
```

Then import from `raylib/...`:

```pengu
invoke "raylib/native/raylib.d" as rl
invoke "raylib/src/penguray"
```

`pengu add` only resolves Git metadata and updates `pengu.toml`/`pengu.lock`;
it runs no install or build scripts and downloads no prebuilt libraries. The
consumer project compiles the vendored raylib/raygui sources with
`[native].c_sources`.

> [!NOTE]
> Safe wrappers work in the default `kind = "pengu"` project created by
> `pengu new`: your application contains no `unsafe`, `extern`, or `raw<T>`, so
> `pengu audit` stays clean. The raw bindings require changing the application
> package to `kind = "cpp"` (or `"hybrid"`) in `pengu.toml`; see
> [Using the raw bindings](#using-the-raw-bindings).

---

## Quick start with safe wrappers

### Basic window, texture, and font

```pengu
invoke "raylib_penguscript/native/raylib.d" as rl
invoke "raylib_penguscript/src/penguray"

main = -> void
  window = penguray::Window(800, 450, "hello raylib")
  window.set_target_fps(60)

  image = penguray::gen_image_checked(64, 64, 8, 8, rl::RED, rl::BLUE)
  texture = penguray::texture_from_image(window, image)
  font = penguray::default_font(window)

  while not window.should_close()
    frame = window.begin_frame()
    frame.clear_background(rl::RAYWHITE)
    texture.draw(ref(frame), 40, 40)
    font.draw(
      ref(frame),
      "hello from PenguScript",
      rl::Vector2(float::from(40.0), float::from(130.0)),
      float::from(24.0),
      float::from(1.0),
      rl::DARKGRAY
    )
```

In this example the window, image, texture, font, and frame are released
automatically in the right order. `frame.clear_background`, `texture.draw`, and
`font.draw` cannot be called without an active frame, and a second live
`FrameGuard` fails with a controlled panic before entering raylib.

### Safe raygui controls

```pengu
invoke "raylib_penguscript/native/raylib.d" as rl
invoke "raylib_penguscript/src/penguray"
invoke "raylib_penguscript/src/pengugui"

main = -> void
  window = penguray::Window(640, 360, "raygui")
  mut name = pengugui::text_input("PenguScript", 128)

  while not window.should_close()
    frame = window.begin_frame()
    frame.clear_background(rl::RAYWHITE)
    pengugui::label(
      ref(frame),
      rl::Rectangle(float::from(20.0), float::from(20.0), float::from(200.0), float::from(24.0)),
      "Name"
    )
    name.textbox(
      ref(frame),
      rl::Rectangle(float::from(20.0), float::from(48.0), float::from(280.0), float::from(32.0))
    )
```

---

## Safe game helpers

The safe layers also cover common game-building operations:

```pengu
invoke "raylib_penguscript/native/raylib.d" as rl
invoke "raylib_penguscript/src/penguray"
invoke "raylib_penguscript/src/pengumath"

main = -> void
  window = penguray::Window(800, 450, "safe game")
  window.set_target_fps(60)

  while not window.should_close()
    frame = window.begin_frame()
    frame.clear_background(rl::RAYWHITE)
    if window.key_down(rl::KeyboardKey::KEY_SPACE)
      frame.draw_circle(rl::Vector2(float::from(400.0), float::from(225.0)), float::from(20.0), rl::BLUE)
    frame.draw_text("safe input and drawing", 20, 20, 20, rl::DARKGRAY)
```

- `Window` exposes size/title/fullscreen/opacity/focus and keyboard, mouse, and
  character input helpers tied to the live window.
- `FrameGuard` exposes common 2D drawing primitives (lines, rectangles,
  circles, triangles, and polygons) with validated finite geometry.
- `ShaderHandle` exposes typed uniform setters (`set_float`, `set_int`,
  `set_vec2/3/4`, `set_matrix`, `set_texture`).
- `pengumath` wraps all `raymath` functions as pure values; the three
  pointer-output helpers return result runes (`OrthoNormalized`, `AxisAngle`,
  `MatrixDecomposition`).
- `try_load_*` factories return `Result<T, string>` for explicit error handling
  with PenguScript `Result` and `?`, while the original loaders keep returning
  invalid handles for compatibility.

### Images, meshes, materials, and callbacks

```pengu
invoke "std/io"
invoke "raylib_penguscript/native/raylib.d" as rl
invoke "raylib_penguscript/src/penguray"

seguir_traza = (nivel: int, mensaje: string) -> void
  if not mensaje.is_empty()
    io::println("log #{nivel}: #{mensaje}")

main = -> void
  window = penguray::Window(640, 360, "assets")
  mut image = penguray::gen_image_gradient_linear(64, 64, 90, rl::RED, rl::BLUE)
  image.resize(128, 128)
  image.flip_horizontal()
  image.set_pixel(0, 0, rl::WHITE)

  texture = penguray::texture_from_image(window, image)
  mut material = penguray::material_default(window)
  material.set_texture(penguray::MATERIAL_MAP_ALBEDO, texture)
  mesh = penguray::gen_mesh_cube(window, float::from(1.0), float::from(1.0), float::from(1.0))
  model = penguray::model_from_sphere(window, float::from(0.5), 12, 12)
  model.set_texture(0, penguray::MATERIAL_MAP_ALBEDO, texture)

  trace = penguray::set_trace_callback(seguir_traza)
  // `trace` uninstalls the callback when it goes out of scope.
```

See [`docs/penguray.md`](docs/penguray.md) for the complete image operation list, material/model
methods and callback threading rules.

---

## Using the raw bindings

Raw bindings call the C API directly and require `unsafe`. In this mode you are
responsible for initialization order, loading/unloading every resource,
matching `BeginDrawing`/`EndDrawing`, and closing the window even on early
exits.

> [!WARNING]
> `pengu new` creates a `kind = "pengu"` package, and `pengu audit` rejects any
> `unsafe`, `extern`, or `raw<T>` in such packages. To call the raw bindings
> from an application, change `kind = "cpp"` (or `"hybrid"`) in `pengu.toml`
> and run `pengu install` again. If you want the compiler and `pengu audit` to
> keep enforcing a safe-only application, keep `kind = "pengu"` and use the
> safe wrappers instead.

```pengu
invoke "raylib_penguscript/native/raylib.d" as rl

main = -> void
  unsafe
    rl::InitWindow(800, 450, "hello raylib (raw)")
    rl::SetTargetFPS(60)

    while not rl::WindowShouldClose()
      rl::BeginDrawing()
      rl::ClearBackground(rl::RAYWHITE)
      rl::DrawText("hello from raw bindings", 40, 40, 24, rl::DARKGRAY)
      rl::EndDrawing()

    rl::CloseWindow()
```

The raw bindings cover every public function in the vendored headers, so they
are the right place for advanced features that the wrappers do not expose yet.
Prefer keeping raw calls in a small module with a safe, validated surface rather
than spreading `unsafe` through application code.

---

## Safe wrappers vs raw bindings

| Concern | Safe wrappers (`src/penguray`, ...) | Raw bindings (`native/*.d.pengu`) |
| :--- | :--- | :--- |
| **Package kind** | Works in `kind = "pengu"` | Requires `kind = "cpp"` or `"hybrid"` |
| **Calling convention** | No `unsafe`, no `raw<T>` | `unsafe` required for every `extern` call |
| **Resource lifetime** | Automatic RAII (`Unload*`/`Close*` in destructors) | Manual `Unload*`/`Close*` |
| **Window/audio lifetime** | Single instance; resources retain context | You control global state and order |
| **Rendering guards** | `FrameGuard`, `with`, `with_shader`, `with_font` | Manual `Begin*`/`End*` |
| **Argument validation** | Dimensions, ranges, paths, buffers, UTF-8 | Raw C contract |
| **raygui buffers** | Bounded `TextInput`, NUL guaranteed | `raw<char>` and capacities |
| **Thread rules** | Non-`Send` handles/guards rejected by checker | `unsafe` and raw pointers allowed |
| **Math** | `pengumath` (all 146 functions, no `unsafe`) | `raymath` requires `unsafe` for every call |
| **Game helpers** | Window/input, common 2D drawing, shader uniforms, images, meshes/materials/models, trace/audio callbacks, `try_load_*` with `Result` | Manual C calls |
| **Function coverage** | Resources, images, meshes/materials/models with animations, dynamic mesh buffers, 9-slice, shaders on materials/models, window/input/gamepad/touch/clipboard, 2D/3D drawing and RAII guards, colors/collisions/cameras, GUI, camera, math, trace/audio/text-file callbacks and audio processors | All 620 raylib functions + raymath, rcamera, rlgl, raygui |

> [!TIP]
> **Recommendation:** start with the safe wrappers. Drop to raw bindings only for
> advanced functions not covered yet (binary file callbacks, low-level rlgl, VR,
> etc.), and wrap those calls in your own safe helpers where possible.

---

## Safety model

- **Context and ownership:** `Window` and `AudioDevice` are process-wide single
  instances guarded atomically in C. GPU resources keep a `shared<WindowState>`
  and audio resources a `shared<AudioState>`, so resources are released before
  their context closes.
- **RAII guards:** `Window.begin_frame()` returns a `FrameGuard` whose
  destructor calls `EndDrawing`, including during panic unwinding.
  `RenderTextureHandle.with`, `CameraRig.with`, `with_shader`, and `with_font`
  restore their state on exit. The C shim uses atomic flags to reject nested
  frames/modes and guards without an active frame before entering raylib.
- **Style safety:** raygui 5.1's `.rgs` parser does not validate lengths or
  property IDs. The C shim validates binary and text property styles and applies
  only in-range properties through `GuiSetStyle`; custom-font style payloads are
  rejected (use `with_font` instead). Invalid style files/buffers return `false`
  from `load_style`/`load_style_from_memory`. Changing or resetting styles while
  `with_font` is active fails with a controlled panic; on exit the previous GUI
  font is restored.
- **Invalid handles:** loaders may return invalid handles when a file cannot be
  loaded. `save`/`save_as_code` return `false` for invalid resources, while
  action methods (duplicate, draw, play, stop, seek, uniform setters, etc.) fail
  with a clear panic before crossing into raylib. Use `is_valid()` or the
  `try_load_*`/`Result` APIs when failure is expected.
- **Numeric validation:** validated float arguments reject `NaN`/infinities,
  and font sizes are bounded to `1..4096`.
- **Threads and `Send`/`Sync`:** `Window`, `AudioDevice`, handles, and guards are
  rejected as non-`Send`; capturing `ref<FrameGuard>` in a thread is rejected.
  `CameraRig` is a copyable value, but the current checker conservatively treats
  it as non-`Send` because it contains an imported binding rune. Perform
  graphics and audio operations on the thread that owns the context.
- **Buffers and audio:** `TextInput` keeps a fixed capacity across `set`/`clear`;
  the C shim bounds `GuiValueBoxFloat` to a temporary buffer, guarantees NUL,
  and validates UTF-8 in `load_font_ex`. `music_from_memory` keeps its own copy
  of the encoded data, and `AudioStreamHandle.update` requires the exact PCM
  byte length. `load_audio_stream` validates sample rate, bit depth, and
  channels.
- **Native boundary:** the C shim has LP64 ABI `_Static_assert`s for the
  structures crossing the boundary, and `pengucam` delegates camera pointer
  operations to C value-based helpers. The raw bindings are still the native
  trust boundary: malformed image/audio/font/style data is parsed by upstream
  raylib/raygui code.
- **Images:** mutation methods (`resize`, `crop`, `flip_*`, `format_to`,
  `tint`, `replace_color`, pixel access, software drawing, ...) operate on a
  deep copy owned by a C-side image registry and commit atomically, so shared
  aliases observe the change and a validation failure leaves the original
  intact. `TextureHandle.update_from_image` requires a frame and matching size.
- **Meshes, materials, and models:** generated meshes upload to the window
  context and are released by RAII; materials keep strong copies of textures
  assigned through the safe API; model index operations validate mesh/material
  indices and preserve textures referenced by the model.
- **Callbacks:** `set_trace_callback` and `set_audio_stream_callback` install
  only top-level callbacks with the documented signatures and return RAII
  guards that uninstall on drop. Only one trace callback and one audio-stream
  callback may be active at a time. Audio callbacks run on the audio thread and
  receive normalized `[-1, 1]` scalar samples; audio processors operate on
  float32 stereo device buffers; `set_save_text_file_callback` wraps text file
  saving. A panic inside a callback aborts the process because unwinding through
  C is undefined. Callback setters take a named `penguray::TraceCallback`,
  `AudioSampleCallback` or `SaveTextCallback`; pass a top-level function
  directly (or a top-level `const` of that callback type).
- **Expanded coverage (0.7–0.9):** `Window` adds configuration flags/exit key,
  monitor, cursor, gamepad, touch/gesture and clipboard APIs; `with_mode2d`,
  `with_blend` and `with_scissor` provide nested-checked RAII guards; 2D/3D
  drawing primitives, splines, triangle fans/strips, instancing and pure
  color/time/random/collision/camera helpers are available without `unsafe`.
  Texture, mesh, material and model wrappers cover filtering/mipmaps, partial
  updates, extra generators, shader assignment, skeletal animations, 9-slice,
  exports, instancing and additional model factories; image, font, wave and
  audio APIs cover bulk data, animations, codepoints, processors and file-save
  callbacks.
- **Limits:** binary/file-loading callbacks, low-level `rlgl`, automation
  events, VR and utility `Mem*` functions remain available through the raw
  bindings with explicit `unsafe`. PenguScript 0.4.0 does not support C
  callbacks returning `string` safely, so loading file-text callbacks are not
  wrapped (saving text is). The package is verified on Linux x64 LP64 with
  Xvfb CI; Windows/macOS/Android/WebAssembly layers are present and buildable,
  but only Linux has full runtime/CI coverage. See the platform table above for
  the exact verification level of each platform.

---

## Documentation

The detailed guides are currently written in Spanish (see the [documentation hub](docs/README.md)):

| Guide | Contents |
| :--- | :--- |
| [docs/README.md](docs/README.md) | Navigation hub and layer architecture diagram |
| [docs/penguray.md](docs/penguray.md) | Context, ownership, guards, resources, and limits of `penguray` |
| [docs/pengugui.md](docs/pengugui.md) | `TextInput`, controls, styles, tooltips, and threading |
| [docs/pengucam.md](docs/pengucam.md) | `CameraRig`, RAII 3D mode, and limits |
| [docs/pengumath.md](docs/pengumath.md) | Safe `raymath` value wrappers and result runes |
| [docs/penguease.md](docs/penguease.md) | Pure easing functions compatible with `reasings.h` |
| [docs/pengulights.md](docs/pengulights.md) | Safe shader lights compatible with `rlights.h` |
| [docs/verificacion.md](docs/verificacion.md) | Tests, contracts, audit, bindgen checks, and troubleshooting |

---

## Development and verification

```sh
scripts/verify.sh
PENGU_SKIP_GRAPHICS=1 scripts/verify.sh   # skip window tests
```

`scripts/verify.sh` runs:

- `pengu fmt --check` and `pengu check`;
- `pengu audit` and `pengu bindgen --check` for all generated bindings;
- `scripts/check-bindings.sh` (header/function coverage and C shim parity);
- `scripts/check-contracts.sh` (compile-time security contracts);
- `tests/headless.pengu`, `tests/invalid_handles.pengu`,
  `tests/callbacks.pengu`, `tests/audio_runtime.pengu` and
  `tests/stress.pengu`, plus `tests/stress_graphics.pengu` and
  `tests/animation_runtime.pengu` when `DISPLAY` is available;
- with `DISPLAY`: `tests/graphics.pengu` and
  `scripts/check-runtime-contracts.sh`.

Other useful commands:

```sh
pengu audit --unsafe --json
pengu run examples/smoke.pengu
pengu run examples/window.pengu
pengu run examples/showcase.pengu
```

---

## Regenerating the bindings

<details>
<summary>Show <code>pengu bindgen</code> commands</summary>

The generated `.d.pengu` files and their hashes in `[binding.generated]` must
stay in sync with the vendored headers:

```sh
R=vendor/raylib/src
pengu bindgen "$R/raylib.h" --realm raylib --out native/raylib.d.pengu
pengu bindgen "$R/raymath.h" -I "$R" \
  --base "$R/raylib.h" --base-realm raylib --base-module native/raylib.d \
  --realm raymath --out native/raymath.d.pengu
pengu bindgen "$R/rcamera.h" -I "$R" --include "$R/raylib.h" \
  --base "$R/raylib.h" --base-realm raylib --base-module native/raylib.d \
  --realm rcamera --out native/rcamera.d.pengu
pengu bindgen "$R/rlgl.h" -I "$R" \
  --base "$R/raylib.h" --base-realm raylib --base-module native/raylib.d \
  --realm rlgl --out native/rlgl.d.pengu
pengu bindgen "vendor/raygui/raygui.h" -I "$R" --include "$R/raylib.h" \
  --base "$R/raylib.h" --base-realm raylib --base-module native/raylib.d \
  --realm raygui --out native/raygui.d.pengu
```

Run `pengu install`, `pengu audit`, and `scripts/check-bindings.sh` after
regenerating. Add `--check` to each `bindgen` command to verify reproducibility
without writing files.

</details>

---

## Project structure

```text
pengu.toml                    manifest, multi-upstream binding metadata, native build
pengu.lock                    package lock
vendor/raylib/                raylib 6.5-dev sources and headers (13c0b0b0)
vendor/raygui/                raygui 5.1-dev header (592ca127)
native/*.d.pengu              generated bindings (5) + safe C shim declarations
native/src/                   raylib/raygui compilation units and C shim
src/lib.pengu                 module that invokes the five raw realms
src/penguray.pengu          safe resources, window/audio, guards
src/pengugui.pengu          safe raygui controls, TextInput, styles
src/pengucam.pengu         CameraRig and RAII 3D mode
src/pengumath.pengu         safe value wrappers for all raymath functions
examples/                     smoke, window, phase0-3, and showcase
tests/                        headless, invalid-handle, graphics, guard, and style fixtures
docs/                         layer guides, logo asset, and verification notes
scripts/                      verification, contracts, binding coverage, runtime checks
```

---

## License

raylib and raygui are distributed under the Zlib license (see
`vendor/*/LICENSE`). The bindings and wrappers in this repository are
distributed under the Zlib license as well.

> [!NOTE]
> The mascot logo in `docs/assets/logo.png` is original artwork created for
> `raylib-penguscript` and is independent of raylib's trademarked logo.
