// Utilities for the raylib-penguscript extended layer.
//
// PenguScript's public API exposes neither raw<T> nor unsafe: this shim keeps
// temporary pointers, bounded buffers, and global window/audio guards in C.
// They are used only from the safe wrappers.
#include <limits.h>
#include <math.h>
#include <stdatomic.h>
#if defined(_WIN32)
#include <windows.h>
#elif defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__) && !defined(__EMSCRIPTEN_THREADS__)
// Single-threaded: locks are no-ops.
#else
#include <pthread.h>
#endif
#include <stdarg.h>
#include <time.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "raymath.h"
#include "rcamera.h"
#include "raygui.h"
#include "rlgl.h"

#include <stddef.h>

#if defined(_WIN32)
typedef SRWLOCK rp_mutex_t;
#define RP_MUTEX_INITIALIZER SRWLOCK_INIT
#define rp_mutex_lock(m) AcquireSRWLockExclusive(m)
#define rp_mutex_unlock(m) ReleaseSRWLockExclusive(m)
#elif defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__) && !defined(__EMSCRIPTEN_THREADS__)
typedef int rp_mutex_t;
#define RP_MUTEX_INITIALIZER 0
#define rp_mutex_lock(m) ((void)(m))
#define rp_mutex_unlock(m) ((void)(m))
#else
typedef pthread_mutex_t rp_mutex_t;
#define RP_MUTEX_INITIALIZER PTHREAD_MUTEX_INITIALIZER
#define rp_mutex_lock(m) pthread_mutex_lock(m)
#define rp_mutex_unlock(m) pthread_mutex_unlock(m)
#endif

// ABI check on 64-bit platforms (LP64 and LLP64) used by the generated
// bindings. 32-bit platforms do not share these sizes. The C shim passes
// these structures by value: if a header changes the layout, it fails
// here at compile time.
#if (defined(__linux__) || defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__) || defined(__DragonFly__) || defined(_WIN32) || defined(__EMSCRIPTEN__)) && (defined(__x86_64__) || defined(__aarch64__) || defined(_M_X64) || defined(__wasm64__))
_Static_assert(sizeof(Image) == 24, "ABI Image");
_Static_assert(offsetof(Image, width) == 8 && offsetof(Image, height) == 12, "ABI Image fields");
_Static_assert(sizeof(Texture) == 20, "ABI Texture");
_Static_assert(offsetof(Texture, id) == 0 && offsetof(Texture, width) == 4, "ABI Texture fields");
_Static_assert(sizeof(Font) == 48, "ABI Font");
_Static_assert(offsetof(Font, texture) == 12 && offsetof(Font, recs) == 32 && offsetof(Font, glyphs) == 40, "ABI Font fields");
_Static_assert(sizeof(AudioStream) == 32, "ABI AudioStream");
_Static_assert(offsetof(AudioStream, sampleRate) == 16 && offsetof(AudioStream, sampleSize) == 20 && offsetof(AudioStream, channels) == 24, "ABI AudioStream fields");
_Static_assert(sizeof(RenderTexture) == 44, "ABI RenderTexture");
_Static_assert(offsetof(RenderTexture, texture) == 4 && offsetof(RenderTexture, depth) == 24, "ABI RenderTexture fields");
_Static_assert(sizeof(Color) == 4, "ABI Color");
_Static_assert(sizeof(Vector2) == 8 && sizeof(Vector3) == 12 && sizeof(Vector4) == 16, "ABI vectors");
_Static_assert(sizeof(Matrix) == 64 && sizeof(Rectangle) == 16, "ABI Matrix/Rectangle");
_Static_assert(sizeof(Camera3D) == 44 && offsetof(Camera3D, fovy) == 36 && offsetof(Camera3D, projection) == 40, "ABI Camera3D");
_Static_assert(sizeof(Camera2D) == 24, "ABI Camera2D");
_Static_assert(sizeof(Mesh) == 120 && sizeof(Shader) == 16 && sizeof(Material) == 40, "ABI Mesh/Shader/Material");
_Static_assert(sizeof(Model) == 136 && sizeof(ModelAnimation) == 48, "ABI Model/ModelAnimation");
_Static_assert(sizeof(Ray) == 24 && sizeof(RayCollision) == 32 && sizeof(BoundingBox) == 24, "ABI Ray/BoundingBox");
_Static_assert(sizeof(Wave) == 24 && sizeof(Sound) == 40 && sizeof(Music) == 56, "ABI Wave/Sound/Music");
_Static_assert(offsetof(Music, ctxData) == 48, "ABI Music ctxData");
_Static_assert(sizeof(GuiStyleProp) == 8, "ABI GuiStyleProp");
#endif

// ---------------------------------------------------------------------------
// Single window and audio device instance (raylib uses global state)
// ---------------------------------------------------------------------------

static atomic_bool rp_window_active = false;
static atomic_bool rp_audio_active = false;
static atomic_bool rp_frame_active = false;
static atomic_bool rp_texture_mode_active = false;
static atomic_bool rp_mode3d_active = false;
static atomic_bool rp_shader_mode_active = false;
static atomic_bool rp_gui_font_active = false;

int rp_window_open(int width, int height, const char *title) {
    if (width <= 0 || height <= 0 || title == NULL) return 0;
    bool expected = false;
    if (!atomic_compare_exchange_strong(&rp_window_active, &expected, true)) return 0;
    InitWindow(width, height, title);
    if (!IsWindowReady()) {
        atomic_store(&rp_window_active, false);
        return 0;
    }
    return 1;
}

void rp_window_close(void) {
    if (atomic_exchange(&rp_window_active, false)) {
        CloseWindow();
        // The safe API guarantees no live guards remain when closing the
        // window; they are cleared anyway to avoid stale state if the
        // shim is used from raw code.
        atomic_store(&rp_frame_active, false);
        atomic_store(&rp_texture_mode_active, false);
        atomic_store(&rp_mode3d_active, false);
        atomic_store(&rp_shader_mode_active, false);
        atomic_store(&rp_gui_font_active, false);
    }
}

int rp_audio_open(void) {
    bool expected = false;
    if (!atomic_compare_exchange_strong(&rp_audio_active, &expected, true)) return 0;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        atomic_store(&rp_audio_active, false);
        return 0;
    }
    return 1;
}

void rp_audio_close(void) {
    if (atomic_exchange(&rp_audio_active, false)) {
        CloseAudioDevice();
    }
}

// ---------------------------------------------------------------------------
// Context guards: prevent nesting frames, drawing modes, and GUI fonts
// ---------------------------------------------------------------------------

static int rp_begin_exclusive(atomic_bool *flag) {
    bool expected = false;
    return atomic_compare_exchange_strong(flag, &expected, true) ? 1 : 0;
}

int rp_frame_begin(void) {
    if (!atomic_load(&rp_window_active)) return 0;
    if (!rp_begin_exclusive(&rp_frame_active)) return 0;
    BeginDrawing();
    return 1;
}

void rp_frame_end(void) {
    if (atomic_exchange(&rp_frame_active, false)) {
        EndDrawing();
    }
}

int rp_texture_mode_begin(RenderTexture target) {
    if (!atomic_load(&rp_frame_active)) return 0;
    if (!rp_begin_exclusive(&rp_texture_mode_active)) return 0;
    BeginTextureMode(target);
    return 1;
}

void rp_texture_mode_end(void) {
    if (atomic_exchange(&rp_texture_mode_active, false)) {
        EndTextureMode();
    }
}

int rp_mode3d_begin(Camera3D camera) {
    if (!atomic_load(&rp_frame_active)) return 0;
    if (!rp_begin_exclusive(&rp_mode3d_active)) return 0;
    BeginMode3D(camera);
    return 1;
}

void rp_mode3d_end(void) {
    if (atomic_exchange(&rp_mode3d_active, false)) {
        EndMode3D();
    }
}

int rp_shader_mode_begin(Shader shader) {
    if (!atomic_load(&rp_frame_active)) return 0;
    if (!rp_begin_exclusive(&rp_shader_mode_active)) return 0;
    BeginShaderMode(shader);
    return 1;
}

void rp_shader_mode_end(void) {
    if (atomic_exchange(&rp_shader_mode_active, false)) {
        EndShaderMode();
    }
}

static Font rp_previous_gui_font = { 0 };

int rp_gui_font_begin(Font font) {
    if (!atomic_load(&rp_frame_active)) return 0;
    if (!rp_begin_exclusive(&rp_gui_font_active)) return 0;
    rp_previous_gui_font = GuiGetFont();
    if (rp_previous_gui_font.texture.id <= 0) rp_previous_gui_font = GetFontDefault();
    GuiSetFont(font);
    return 1;
}

void rp_gui_font_end(void) {
    if (atomic_exchange(&rp_gui_font_active, false)) {
        GuiSetFont(rp_previous_gui_font);
    }
}

// ---------------------------------------------------------------------------
// Camera: operations by value (avoids raw<Camera3D> in wrappers)
// ---------------------------------------------------------------------------

Vector3 rp_camera_forward(Camera3D camera) {
    return GetCameraForward(&camera);
}

Vector3 rp_camera_up(Camera3D camera) {
    return GetCameraUp(&camera);
}

Vector3 rp_camera_right(Camera3D camera) {
    return GetCameraRight(&camera);
}

Camera3D rp_camera_move_forward(Camera3D camera, float distance, bool moveInWorldPlane) {
    CameraMoveForward(&camera, distance, moveInWorldPlane);
    return camera;
}

Camera3D rp_camera_move_up(Camera3D camera, float distance) {
    CameraMoveUp(&camera, distance);
    return camera;
}

Camera3D rp_camera_move_right(Camera3D camera, float distance, bool moveInWorldPlane) {
    CameraMoveRight(&camera, distance, moveInWorldPlane);
    return camera;
}

Camera3D rp_camera_move_to_target(Camera3D camera, float distance) {
    CameraMoveToTarget(&camera, distance);
    return camera;
}

Camera3D rp_camera_yaw(Camera3D camera, float angle, bool rotateAroundTarget) {
    CameraYaw(&camera, angle, rotateAroundTarget);
    return camera;
}

Camera3D rp_camera_pitch(Camera3D camera, float angle, bool lockView, bool rotateAroundTarget, bool rotateUp) {
    CameraPitch(&camera, angle, lockView, rotateAroundTarget, rotateUp);
    return camera;
}

Camera3D rp_camera_roll(Camera3D camera, float angle) {
    CameraRoll(&camera, angle);
    return camera;
}

Matrix rp_camera_view_matrix(Camera3D camera) {
    return GetCameraViewMatrix(&camera);
}

Matrix rp_camera_projection_matrix(Camera3D camera, float aspect) {
    return GetCameraProjectionMatrix(&camera, aspect);
}

// ---------------------------------------------------------------------------
// raymath: functions with output parameters converted to values
// ---------------------------------------------------------------------------

Vector3 rp_raymath_vector3_orthonormalize_v1(Vector3 v1, Vector3 v2) {
    Vector3OrthoNormalize(&v1, &v2);
    return v1;
}

Vector3 rp_raymath_vector3_orthonormalize_v2(Vector3 v1, Vector3 v2) {
    Vector3OrthoNormalize(&v1, &v2);
    return v2;
}

Vector3 rp_raymath_quaternion_axis(Vector4 q) {
    Vector3 axis = { 0 };
    float angle = 0.0f;
    QuaternionToAxisAngle(q, &axis, &angle);
    return axis;
}

float rp_raymath_quaternion_angle(Vector4 q) {
    Vector3 axis = { 0 };
    float angle = 0.0f;
    QuaternionToAxisAngle(q, &axis, &angle);
    return angle;
}

Vector3 rp_raymath_matrix_decompose_translation(Matrix mat) {
    Vector3 translation = { 0 };
    Vector4 rotation = { 0 };
    Vector3 scale = { 0 };
    MatrixDecompose(mat, &translation, &rotation, &scale);
    return translation;
}

Vector4 rp_raymath_matrix_decompose_rotation(Matrix mat) {
    Vector3 translation = { 0 };
    Vector4 rotation = { 0 };
    Vector3 scale = { 0 };
    MatrixDecompose(mat, &translation, &rotation, &scale);
    return rotation;
}

Vector3 rp_raymath_matrix_decompose_scale(Matrix mat) {
    Vector3 translation = { 0 };
    Vector4 rotation = { 0 };
    Vector3 scale = { 0 };
    MatrixDecompose(mat, &translation, &rotation, &scale);
    return scale;
}

// ---------------------------------------------------------------------------
// Shaders: typed uniforms without exposing pointers
// ---------------------------------------------------------------------------

int rp_shader_set_float(Shader shader, int locIndex, float value) {
    if (shader.id == 0 || locIndex < 0) return 0;
    SetShaderValue(shader, locIndex, &value, SHADER_UNIFORM_FLOAT);
    return 1;
}

int rp_shader_set_int(Shader shader, int locIndex, int value) {
    if (shader.id == 0 || locIndex < 0) return 0;
    SetShaderValue(shader, locIndex, &value, SHADER_UNIFORM_INT);
    return 1;
}

int rp_shader_set_vec2(Shader shader, int locIndex, Vector2 value) {
    if (shader.id == 0 || locIndex < 0) return 0;
    SetShaderValue(shader, locIndex, &value, SHADER_UNIFORM_VEC2);
    return 1;
}

int rp_shader_set_vec3(Shader shader, int locIndex, Vector3 value) {
    if (shader.id == 0 || locIndex < 0) return 0;
    SetShaderValue(shader, locIndex, &value, SHADER_UNIFORM_VEC3);
    return 1;
}

int rp_shader_set_vec4(Shader shader, int locIndex, Vector4 value) {
    if (shader.id == 0 || locIndex < 0) return 0;
    SetShaderValue(shader, locIndex, &value, SHADER_UNIFORM_VEC4);
    return 1;
}

int rp_shader_set_matrix(Shader shader, int locIndex, Matrix value) {
    if (shader.id == 0 || locIndex < 0) return 0;
    SetShaderValueMatrix(shader, locIndex, value);
    return 1;
}

int rp_shader_set_texture(Shader shader, int locIndex, Texture2D texture) {
    if (shader.id == 0 || locIndex < 0 || texture.id == 0) return 0;
    SetShaderValueTexture(shader, locIndex, texture);
    return 1;
}

// ---------------------------------------------------------------------------
// Fonts: UTF-8 codepoints without exposing int*
// ---------------------------------------------------------------------------

// Decodes a strict UTF-8 codepoint. Returns -1 at the end or if the
// sequence is invalid (continuation bytes, overlong, surrogates, or
// codepoints outside U+10FFFF).
static int rp_next_codepoint(const unsigned char *text, size_t len, size_t *pos, int *ok) {
    size_t i = *pos;
    if (i >= len) return -1;
    unsigned char c = text[i++];
    unsigned int cp;
    if (c < 0x80) {
        cp = c;
    } else if (c >= 0xC2 && c <= 0xDF) {
        if (i >= len || (text[i] & 0xC0) != 0x80) { *ok = 0; *pos = len; return -1; }
        cp = ((unsigned int)(c & 0x1F) << 6) | (text[i++] & 0x3F);
    } else if (c >= 0xE0 && c <= 0xEF) {
        if (i + 1 >= len || (text[i] & 0xC0) != 0x80 || (text[i + 1] & 0xC0) != 0x80) {
            *ok = 0; *pos = len; return -1;
        }
        cp = ((unsigned int)(c & 0x0F) << 12) | ((unsigned int)(text[i] & 0x3F) << 6) | (text[i + 1] & 0x3F);
        if (cp < 0x800 || (cp >= 0xD800 && cp <= 0xDFFF)) { *ok = 0; *pos = len; return -1; }
        i += 2;
    } else if (c >= 0xF0 && c <= 0xF4) {
        if (i + 2 >= len || (text[i] & 0xC0) != 0x80 || (text[i + 1] & 0xC0) != 0x80 || (text[i + 2] & 0xC0) != 0x80) {
            *ok = 0; *pos = len; return -1;
        }
        cp = ((unsigned int)(c & 0x07) << 18) | ((unsigned int)(text[i] & 0x3F) << 12) | ((unsigned int)(text[i + 1] & 0x3F) << 6) | (text[i + 2] & 0x3F);
        if (cp < 0x10000 || cp > 0x10FFFF) { *ok = 0; *pos = len; return -1; }
        i += 3;
    } else {
        *ok = 0; *pos = len; return -1;
    }
    *pos = i;
    return (int)cp;
}

Font rp_load_font_ex_utf8(const char *fileName, int fontSize, const char *utf8, size_t len) {
    Font empty = { 0 };
    if (fileName == NULL || utf8 == NULL || fontSize <= 0 || len > (size_t)INT_MAX) return empty;
    if (len > (size_t)INT_MAX / sizeof(int)) return empty;

    int count = 0;
    int ok = 1;
    size_t pos = 0;
    while (pos < len) {
        rp_next_codepoint((const unsigned char *)utf8, len, &pos, &ok);
        if (!ok) return empty;
        count++;
    }
    int *codepoints = NULL;
    if (count > 1000000) return empty; // defensive codepoint limit
    if (count > 0) {
        codepoints = (int *)malloc(sizeof(int) * (size_t)count);
        if (codepoints == NULL) return empty;
        size_t index = 0;
        pos = 0;
        while (pos < len) {
            int cp = rp_next_codepoint((const unsigned char *)utf8, len, &pos, &ok);
            if (cp >= 0) codepoints[index++] = cp;
        }
    }
    Font font = LoadFontEx(fileName, fontSize, codepoints, count);
    free(codepoints);
    return font;
}

Font rp_load_font_sdf(const char *fileName, int fontSize) {
    Font font = { 0 };
    if (fileName == NULL || fontSize <= 0) return font;
    int dataSize = 0;
    unsigned char *data = LoadFileData(fileName, &dataSize);
    if (data == NULL || dataSize <= 0) return font;

    font.baseSize = fontSize;
    font.glyphCount = 95;
    font.glyphs = LoadFontData(data, dataSize, fontSize, NULL, 0, FONT_SDF, &font.glyphCount);
    if (font.glyphs == NULL) {
        UnloadFileData(data);
        font.glyphCount = 0;
        return font;
    }

    Image atlas = GenImageFontAtlas(font.glyphs, &font.recs, font.glyphCount, fontSize, 0, 1);
    if (atlas.data == NULL) {
        UnloadFontData(font.glyphs, font.glyphCount);
        UnloadFileData(data);
        font.glyphs = NULL;
        font.glyphCount = 0;
        return font;
    }

    font.texture = LoadTextureFromImage(atlas);
    UnloadImage(atlas);
    UnloadFileData(data);
    return font;
}

int rp_font_codepoint_at(Font font, int index) {
    if (font.glyphs == NULL || index < 0 || index >= font.glyphCount) return -1;
    return font.glyphs[index].value;
}

Shader rp_load_shader_fragment(const char *fileName) {
    Shader empty = { 0 };
    if (fileName == NULL) return empty;
    return LoadShader(NULL, fileName);
}

// ---------------------------------------------------------------------------
// Audio: own copy for in-memory music and validation of UpdateAudioStream
// ---------------------------------------------------------------------------

typedef struct RpMusicOwned {
    void *ctxData;
    unsigned char *data;
    struct RpMusicOwned *next;
} RpMusicOwned;

static RpMusicOwned *rp_music_owned = NULL;
static rp_mutex_t rp_music_mutex = RP_MUTEX_INITIALIZER;

Music rp_music_stream_from_memory(const char *fileType, const char *data, size_t len) {
    Music empty = { 0 };
    if (fileType == NULL || data == NULL || len == 0 || len > (size_t)INT_MAX) return empty;
    unsigned char *copy = (unsigned char *)malloc(len);
    if (copy == NULL) return empty;
    memcpy(copy, data, len);
    Music music = LoadMusicStreamFromMemory(fileType, copy, (int)len);
    if (!IsMusicValid(music) || music.ctxData == NULL) {
        if (IsMusicValid(music)) UnloadMusicStream(music);
        free(copy);
        return empty;
    }
    RpMusicOwned *node = (RpMusicOwned *)malloc(sizeof(RpMusicOwned));
    if (node == NULL) {
        UnloadMusicStream(music);
        free(copy);
        return empty;
    }
    node->ctxData = music.ctxData;
    node->data = copy;
    rp_mutex_lock(&rp_music_mutex);
    node->next = rp_music_owned;
    rp_music_owned = node;
    rp_mutex_unlock(&rp_music_mutex);
    return music;
}

void rp_unload_music_stream(Music music) {
    RpMusicOwned *node = NULL;
    rp_mutex_lock(&rp_music_mutex);
    RpMusicOwned **link = &rp_music_owned;
    while (*link != NULL) {
        if ((*link)->ctxData == music.ctxData) {
            node = *link;
            *link = node->next;
            break;
        }
        link = &(*link)->next;
    }
    rp_mutex_unlock(&rp_music_mutex);
    UnloadMusicStream(music);
    if (node != NULL) {
        free(node->data);
        free(node);
    }
}

void rp_update_audio_stream(AudioStream stream, const char *data, size_t dataLen, int frames) {
    if (data == NULL || frames <= 0) return;
    if (stream.sampleSize != 8 && stream.sampleSize != 16 && stream.sampleSize != 32) return;
    if (stream.channels == 0) return;
    size_t bytesPerFrame = (size_t)stream.channels * ((size_t)stream.sampleSize / 8);
    if (bytesPerFrame == 0) return;
    if ((size_t)frames > (size_t)INT_MAX / bytesPerFrame) return;
    if (dataLen != (size_t)frames * bytesPerFrame) return;
    UpdateAudioStream(stream, (const void *)data, frames);
}

int rp_audio_stream_validate(unsigned int sampleRate, unsigned int sampleSize, unsigned int channels) {
    if (sampleRate == 0 || sampleRate > 192000) return 0;
    if (sampleSize != 8 && sampleSize != 16 && sampleSize != 32) return 0;
    if (channels == 0 || channels > 8) return 0;
    return 1;
}

// ---------------------------------------------------------------------------
// Audio helpers: typed PCM updates, raw sample copies and built-in effects
// ---------------------------------------------------------------------------

void rp_audio_stream_update_f32(AudioStream stream, const float *data, int count, int frames) {
    if (data == NULL || count <= 0 || frames <= 0) return;
    if (stream.sampleSize != 32 || stream.channels == 0) return;
    if (count != frames * (int)stream.channels) return;
    UpdateAudioStream(stream, (const void *)data, frames);
}

void rp_audio_stream_update_i16(AudioStream stream, const short *data, int count, int frames) {
    if (data == NULL || count <= 0 || frames <= 0) return;
    if (stream.sampleSize != 16 || stream.channels == 0) return;
    if (count != frames * (int)stream.channels) return;
    UpdateAudioStream(stream, (const void *)data, frames);
}

int rp_wave_copy_i16(Wave wave, short *out, int count) {
    if (wave.data == NULL || out == NULL || count <= 0) return 0;
    if (wave.sampleSize != 16) return 0;
    if ((unsigned long)count > (unsigned long)wave.frameCount * (unsigned long)wave.channels) return 0;
    memcpy(out, wave.data, (size_t)count * sizeof(short));
    return 1;
}

static atomic_bool rp_effects_active = false;
static atomic_bool rp_effects_lpf_enabled = false;
static _Atomic float rp_effects_lpf_k = 0.0f;
static atomic_bool rp_effects_delay_enabled = false;
static float rp_effects_lpf_low[2] = { 0.0f, 0.0f };
static float *rp_effects_delay_buffer = NULL;
#define RP_EFFECTS_DELAY_SIZE 96000u
static unsigned int rp_effects_delay_read = 2u;
static unsigned int rp_effects_delay_write = 0u;

static void rp_effects_lpf_trampoline(void *buffer, unsigned int frames) {
    if (buffer == NULL || !atomic_load(&rp_effects_lpf_enabled)) return;
    float k = atomic_load(&rp_effects_lpf_k);
    float *p = (float *)buffer;
    for (unsigned int i = 0; i < frames * 2u; i += 2u) {
        for (unsigned int c = 0; c < 2u; c++) {
            float sample = p[i + c];
            rp_effects_lpf_low[c] += k * (sample - rp_effects_lpf_low[c]);
            p[i + c] = rp_effects_lpf_low[c];
        }
    }
}

static void rp_effects_delay_trampoline(void *buffer, unsigned int frames) {
    if (buffer == NULL || !atomic_load(&rp_effects_delay_enabled)) return;
    if (rp_effects_delay_buffer == NULL) return;
    float *p = (float *)buffer;
    for (unsigned int i = 0; i < frames * 2u; i += 2u) {
        float left_delay = rp_effects_delay_buffer[rp_effects_delay_read++];
        float right_delay = rp_effects_delay_buffer[rp_effects_delay_read++];
        if (rp_effects_delay_read >= RP_EFFECTS_DELAY_SIZE) rp_effects_delay_read = 0u;
        rp_effects_delay_buffer[rp_effects_delay_write++] = p[i];
        rp_effects_delay_buffer[rp_effects_delay_write++] = p[i + 1u];
        if (rp_effects_delay_write >= RP_EFFECTS_DELAY_SIZE) rp_effects_delay_write = 0u;
        p[i] = 0.5f * p[i] + 0.5f * left_delay;
        p[i + 1u] = 0.5f * p[i + 1u] + 0.5f * right_delay;
    }
}

int rp_audio_effects_attach(AudioStream stream) {
    if (!IsAudioStreamValid(stream)) return 0;
    bool expected = false;
    if (!atomic_compare_exchange_strong(&rp_effects_active, &expected, true)) return 0;
    if (rp_effects_delay_buffer == NULL) {
        rp_effects_delay_buffer = (float *)calloc(RP_EFFECTS_DELAY_SIZE, sizeof(float));
        if (rp_effects_delay_buffer == NULL) {
            atomic_store(&rp_effects_active, false);
            return 0;
        }
    }
    rp_effects_lpf_low[0] = 0.0f;
    rp_effects_lpf_low[1] = 0.0f;
    rp_effects_delay_read = 2u;
    rp_effects_delay_write = 0u;
    memset(rp_effects_delay_buffer, 0, RP_EFFECTS_DELAY_SIZE * sizeof(float));
    atomic_store(&rp_effects_lpf_enabled, false);
    atomic_store(&rp_effects_delay_enabled, false);
    AttachAudioStreamProcessor(stream, rp_effects_lpf_trampoline);
    AttachAudioStreamProcessor(stream, rp_effects_delay_trampoline);
    return 1;
}

void rp_audio_effects_detach(AudioStream stream) {
    if (atomic_exchange(&rp_effects_active, false)) {
        if (IsAudioStreamValid(stream)) {
            DetachAudioStreamProcessor(stream, rp_effects_lpf_trampoline);
            DetachAudioStreamProcessor(stream, rp_effects_delay_trampoline);
        }
        atomic_store(&rp_effects_lpf_enabled, false);
        atomic_store(&rp_effects_delay_enabled, false);
    }
}

void rp_audio_effects_set_lowpass(int enabled, float cutoff) {
    float c = cutoff;
    if (!(c > 0.0f)) c = 70.0f / 44100.0f;
    atomic_store(&rp_effects_lpf_k, c / (c + 0.1591549431f));
    atomic_store(&rp_effects_lpf_enabled, enabled != 0);
}

void rp_audio_effects_set_delay(int enabled) {
    atomic_store(&rp_effects_delay_enabled, enabled != 0);
}

static atomic_bool rp_mixed_exp_active = false;
static _Atomic float rp_mixed_exp_value = 1.0f;
static float rp_mixed_exp_average[400] = { 0.0f };

static void rp_mixed_exponent_trampoline(void *buffer, unsigned int frames) {
    if (buffer == NULL || frames == 0u) return;
    float exponent = atomic_load(&rp_mixed_exp_value);
    float *samples = (float *)buffer;
    float average = 0.0f;
    for (unsigned int frame = 0; frame < frames; frame++) {
        float *left = &samples[frame * 2u];
        float *right = &samples[frame * 2u + 1u];
        *left = powf(fabsf(*left), exponent) * ((*left < 0.0f) ? -1.0f : 1.0f);
        *right = powf(fabsf(*right), exponent) * ((*right < 0.0f) ? -1.0f : 1.0f);
        average += fabsf(*left) / (float)frames;
        average += fabsf(*right) / (float)frames;
    }
    for (int i = 0; i < 399; i++) rp_mixed_exp_average[i] = rp_mixed_exp_average[i + 1];
    rp_mixed_exp_average[399] = average;
}

int rp_audio_mixed_exponent_attach(float exponent) {
    bool expected = false;
    if (!atomic_compare_exchange_strong(&rp_mixed_exp_active, &expected, true)) return 0;
    atomic_store(&rp_mixed_exp_value, exponent);
    for (int i = 0; i < 400; i++) rp_mixed_exp_average[i] = 0.0f;
    AttachAudioMixedProcessor(rp_mixed_exponent_trampoline);
    return 1;
}

void rp_audio_mixed_exponent_set(float exponent) {
    atomic_store(&rp_mixed_exp_value, exponent);
}

float rp_audio_mixed_exponent_average(int index) {
    if (index < 0 || index >= 400) return 0.0f;
    return rp_mixed_exp_average[index];
}

void rp_audio_mixed_exponent_detach(void) {
    if (atomic_exchange(&rp_mixed_exp_active, false)) {
        DetachAudioMixedProcessor(rp_mixed_exponent_trampoline);
    }
}


// ---------------------------------------------------------------------------
// raygui: bounded buffers, copied tooltip, and validated style
// ---------------------------------------------------------------------------

int rp_gui_text_box(Rectangle bounds, char *text, int textSize, bool editMode) {
    if (text == NULL || textSize <= 0) return 0;
    text[textSize - 1] = '\0';
    int result = GuiTextBox(bounds, text, textSize, editMode);
    text[textSize - 1] = '\0';
    return result;
}

int rp_gui_value_box_float(Rectangle bounds, const char *text, char *textValue, int textCapacity, float *value, bool editMode) {
    if (textValue == NULL || textCapacity <= 0 || value == NULL) return 0;
    char buffer[64];
    memset(buffer, 0, sizeof(buffer));
    size_t copy = strlen(textValue);
    if (copy >= (size_t)textCapacity) copy = (size_t)textCapacity - 1;
    if (copy >= sizeof(buffer)) copy = sizeof(buffer) - 1;
    memcpy(buffer, textValue, copy);
    buffer[copy] = '\0';
    int result = GuiValueBoxFloat(bounds, text, buffer, value, editMode);
    buffer[sizeof(buffer) - 1] = '\0';
    size_t outLen = strlen(buffer);
    if (outLen >= (size_t)textCapacity) outLen = (size_t)textCapacity - 1;
    memcpy(textValue, buffer, outLen);
    textValue[outLen] = '\0';
    return result;
}

int rp_gui_text_input_box(Rectangle bounds, const char *title, const char *message, char *text, int textSize, const char *btnText, int *btnActive, bool *secretViewActive) {
    if (text == NULL || textSize <= 0) return 0;
    text[textSize - 1] = '\0';
    int result = GuiTextInputBox(bounds, title, message, text, textSize, btnText, btnActive, secretViewActive);
    text[textSize - 1] = '\0';
    return result;
}

static char *rp_tooltip_copy = NULL;
static rp_mutex_t rp_tooltip_mutex = RP_MUTEX_INITIALIZER;

void rp_gui_set_tooltip(const char *text) {
    char *copy = NULL;
    if (text != NULL) {
        size_t len = strlen(text);
        copy = (char *)malloc(len + 1);
        if (copy != NULL) memcpy(copy, text, len + 1);
    }
    rp_mutex_lock(&rp_tooltip_mutex);
    char *old = rp_tooltip_copy;
    rp_tooltip_copy = copy;
    GuiSetTooltip(rp_tooltip_copy);
    rp_mutex_unlock(&rp_tooltip_mutex);
    free(old);
}

// Return codes for style loads:
//   1 = loaded, 0 = invalid or unsupported argument/buffer,
//   -1 = forbidden while with_font is active.
//
// raygui 5.1 does not validate lengths or ids when parsing .rgs: out-of-range
// ids write outside guiStyle and inconsistent sizes read outside the
// buffer. The shim validates and applies properties directly with GuiSetStyle,
// rejecting custom font sections (use with_font for that).
#define RP_MAX_STYLE_BYTES (4u * 1024u * 1024u)
#define RP_MAX_STYLE_PROPERTIES 4096
#define RP_GUI_MAX_CONTROLS 16
#define RP_GUI_MAX_PROPERTIES 24

typedef struct RpStyleProperty {
    int control;
    int property;
    unsigned int value;
} RpStyleProperty;

static int rp_gui_style_property_valid(int control, int property) {
    return control >= 0 && control < RP_GUI_MAX_CONTROLS &&
           property >= 0 && property < RP_GUI_MAX_PROPERTIES;
}

static int rp_gui_validate_binary_style(const unsigned char *data, size_t len) {
    if (data == NULL || len < 12 || len > (size_t)INT_MAX) return 0;
    if (memcmp(data, "rGS ", 4) != 0) return 0;

    int16_t version = 0;
    int32_t propertyCount = 0;
    memcpy(&version, data + 4, sizeof(version));
    memcpy(&propertyCount, data + 8, sizeof(propertyCount));
    if (version < 200 || version > 600) return 0;
    if (propertyCount < 0 || propertyCount > RP_MAX_STYLE_PROPERTIES) return 0;

    size_t offset = 12;
    size_t propertiesBytes = (size_t)propertyCount * 8u;
    if (propertiesBytes / 8u != (size_t)propertyCount) return 0;
    if (offset + propertiesBytes + 4u < offset) return 0;
    if (offset + propertiesBytes + 4u > len) return 0;

    for (int i = 0; i < propertyCount; i++) {
        int16_t control = 0;
        int16_t property = 0;
        memcpy(&control, data + offset + (size_t)i * 8u, sizeof(control));
        memcpy(&property, data + offset + (size_t)i * 8u + 2u, sizeof(property));
        if (!rp_gui_style_property_valid((int)control, (int)property)) return 0;
    }

    int32_t fontDataSize = 0;
    memcpy(&fontDataSize, data + offset + propertiesBytes, sizeof(fontDataSize));
    if (fontDataSize != 0) return 0; // custom font: use with_font
    return 1;
}

static void rp_gui_apply_binary_style(const unsigned char *data) {
    int32_t propertyCount = 0;
    memcpy(&propertyCount, data + 8, sizeof(propertyCount));
    size_t offset = 12;
    for (int i = 0; i < propertyCount; i++) {
        int16_t control = 0;
        int16_t property = 0;
        uint32_t value = 0;
        memcpy(&control, data + offset + (size_t)i * 8u, sizeof(control));
        memcpy(&property, data + offset + (size_t)i * 8u + 2u, sizeof(property));
        memcpy(&value, data + offset + (size_t)i * 8u + 4u, sizeof(value));
        GuiSetStyle((int)control, (int)property, (int)value);
    }
}

// Parses a line of text .rgs. Returns 1 if it is a valid property,
// 0 if it should be ignored, and -1 if the file is invalid or uses a font.
static int rp_gui_parse_text_line(const char *line, size_t length, RpStyleProperty *out) {
    while (length > 0 && (line[length - 1] == '\r' || line[length - 1] == '\n')) length--;
    size_t start = 0;
    while (start < length && (line[start] == ' ' || line[start] == '\t')) start++;
    if (start == length || line[start] == '#' || line[start] == ';') return 0;
    if (length - start >= 4096) return -1;

    char buffer[4096];
    memcpy(buffer, line + start, length - start);
    buffer[length - start] = '\0';

    if (buffer[0] == 'v') {
        int version = 0;
        if (sscanf(buffer, "v %d", &version) != 1) return -1;
        if (version < 200 || version > 600) return -1;
        return 0;
    }
    if (buffer[0] == 'p') {
        int control = 0;
        int property = 0;
        unsigned int value = 0;
        if (sscanf(buffer, "p %d %d %x", &control, &property, &value) != 3) return -1;
        if (!rp_gui_style_property_valid(control, property)) return -1;
        out->control = control;
        out->property = property;
        out->value = value;
        return 1;
    }
    // 'f' loads fonts from the style; it is not accepted in the safe layer.
    return -1;
}

static int rp_gui_validate_text_style(const unsigned char *data, size_t len) {
    size_t position = 0;
    while (position < len) {
        size_t lineEnd = position;
        while (lineEnd < len && data[lineEnd] != '\n') lineEnd++;
        RpStyleProperty property;
        int result = rp_gui_parse_text_line((const char *)data + position, lineEnd - position, &property);
        if (result < 0) return 0;
        position = lineEnd < len ? lineEnd + 1 : len;
    }
    return 1;
}

static void rp_gui_apply_text_style(const unsigned char *data, size_t len) {
    size_t position = 0;
    while (position < len) {
        size_t lineEnd = position;
        while (lineEnd < len && data[lineEnd] != '\n') lineEnd++;
        RpStyleProperty property;
        if (rp_gui_parse_text_line((const char *)data + position, lineEnd - position, &property) == 1) {
            GuiSetStyle(property.control, property.property, (int)property.value);
        }
        position = lineEnd < len ? lineEnd + 1 : len;
    }
}

static int rp_gui_read_style_file(const char *path, unsigned char **data, size_t *len) {
    *data = NULL;
    *len = 0;
    FILE *file = fopen(path, "rb");
    if (file == NULL) return 0;
    if (fseek(file, 0, SEEK_END) != 0) { fclose(file); return 0; }
    long size = ftell(file);
    if (size < 0 || (size_t)size > RP_MAX_STYLE_BYTES) { fclose(file); return 0; }
    rewind(file);
    unsigned char *buffer = (unsigned char *)malloc(size > 0 ? (size_t)size : 1u);
    if (buffer == NULL) { fclose(file); return 0; }
    if (size > 0 && fread(buffer, 1, (size_t)size, file) != (size_t)size) {
        free(buffer);
        fclose(file);
        return 0;
    }
    fclose(file);
    *data = buffer;
    *len = (size_t)size;
    return 1;
}

int rp_gui_load_style(const char *path) {
    if (path == NULL) return 0;
    if (atomic_load(&rp_gui_font_active)) return -1;
    unsigned char *data = NULL;
    size_t len = 0;
    if (!rp_gui_read_style_file(path, &data, &len)) return 0;
    int loaded = 0;
    if (len > 0 && data[0] == '#') {
        if (rp_gui_validate_text_style(data, len)) {
            rp_gui_apply_text_style(data, len);
            loaded = 1;
        }
    } else if (rp_gui_validate_binary_style(data, len)) {
        rp_gui_apply_binary_style(data);
        loaded = 1;
    }
    free(data);
    return loaded;
}

int rp_gui_load_style_default(void) {
    if (atomic_load(&rp_gui_font_active)) return -1;
    GuiLoadStyleDefault();
    return 1;
}

int rp_gui_load_style_from_memory(const char *data, size_t len) {
    if (data == NULL || len < 12 || len > (size_t)INT_MAX) return 0;
    if (!rp_gui_validate_binary_style((const unsigned char *)data, len)) return 0;
    if (atomic_load(&rp_gui_font_active)) return -1;
    rp_gui_apply_binary_style((const unsigned char *)data);
    return 1;
}

// ---------------------------------------------------------------------------
// Images: texture updates and safe copies
// ---------------------------------------------------------------------------

int rp_update_texture(Texture2D texture, Image image) {
    if (!IsTextureValid(texture) || !IsImageValid(image)) return 0;
    if (texture.width != image.width || texture.height != image.height) return 0;
    if (image.format != texture.format) return 0;
    if (image.data == NULL) return 0;
    UpdateTexture(texture, image.data);
    return 1;
}

// ---------------------------------------------------------------------------
// Materials and meshes
// ---------------------------------------------------------------------------

#define RP_MATERIAL_MAP_COUNT 11
#define RP_MATERIAL_PARAM_COUNT 4

int rp_mesh_upload(Mesh *mesh, int dynamic) {
    if (mesh == NULL) return 0;
    if (mesh->vertexCount <= 0 || mesh->triangleCount < 0) return 0;
    if (mesh->vertices == NULL) return 0;
    // In raylib 6.5 the GenMesh* generators already upload the mesh to the GPU.
    if (mesh->vaoId != 0) return 1;
    UploadMesh(mesh, dynamic != 0);
    return mesh->vaoId != 0 ? 1 : 0;
}

void rp_mesh_generate_tangents(Mesh *mesh) {
    if (mesh == NULL) return;
    if (mesh->vertexCount <= 0) return;
    GenMeshTangents(mesh);
}


BoundingBox rp_mesh_bounding_box(Mesh mesh) {
    return GetMeshBoundingBox(mesh);
}

void rp_draw_mesh(Mesh mesh, Material material, Matrix transform) {
    DrawMesh(mesh, material, transform);
}

// ---------------------------------------------------------------------------
// Safe callbacks: the shim keeps the top-level pointer and provides
// a C trampoline with a scalar signature (no raw pointers to PenguScript).
// ---------------------------------------------------------------------------

typedef void (*RpTraceCallback)(int, const char *);
typedef float (*RpAudioSampleCallback)(uint32_t, uint32_t, float);

static atomic_bool rp_trace_active = false;
static _Atomic(RpTraceCallback) rp_trace_fn = NULL;

static void rp_trace_trampoline(int logLevel, const char *text, va_list args) {
    char buffer[1024];
    buffer[0] = '\0';
    if (text != NULL) {
        vsnprintf(buffer, sizeof(buffer), text, args);
        buffer[sizeof(buffer) - 1] = '\0';
    }
    RpTraceCallback fn = atomic_load(&rp_trace_fn);
    if (fn != NULL) fn(logLevel, buffer);
}

int rp_trace_callback_install(RpTraceCallback callback) {
    if (callback == NULL) return 0;
    bool expected = false;
    if (!atomic_compare_exchange_strong(&rp_trace_active, &expected, true)) return 0;
    atomic_store(&rp_trace_fn, callback);
    SetTraceLogCallback(rp_trace_trampoline);
    return 1;
}

void rp_trace_callback_clear(void) {
    if (atomic_exchange(&rp_trace_active, false)) {
        SetTraceLogCallback(NULL);
        atomic_store(&rp_trace_fn, NULL);
    }
}

// Only one active stream callback at a time: raylib does not pass context to
// the callback and the trampoline needs to know how to convert the buffer.
static atomic_bool rp_audio_cb_active = false;
static _Atomic(RpAudioSampleCallback) rp_audio_cb_fn = NULL;
static int rp_audio_cb_sample_size = 0;
static int rp_audio_cb_channels = 0;

static float rp_audio_read_sample(const void *buffer, size_t index, int sampleSize) {
    if (sampleSize == 8) {
        const unsigned char *p = (const unsigned char *)buffer;
        return ((float)p[index] - 128.0f) / 128.0f;
    }
    if (sampleSize == 16) {
        const short *p = (const short *)buffer;
        return (float)p[index] / 32768.0f;
    }
    const float *p = (const float *)buffer;
    return p[index];
}

static void rp_audio_write_sample(void *buffer, size_t index, int sampleSize, float value) {
    if (value > 1.0f) value = 1.0f;
    if (value < -1.0f) value = -1.0f;
    if (sampleSize == 8) {
        unsigned char *p = (unsigned char *)buffer;
        p[index] = (unsigned char)(value * 127.0f + 128.0f);
    } else if (sampleSize == 16) {
        short *p = (short *)buffer;
        p[index] = (short)(value * 32767.0f);
    } else {
        float *p = (float *)buffer;
        p[index] = value;
    }
}

static void rp_audio_stream_trampoline(void *buffer, unsigned int frames) {
    if (buffer == NULL) return;
    RpAudioSampleCallback fn = atomic_load(&rp_audio_cb_fn);
    if (fn == NULL) return;
    int channels = rp_audio_cb_channels;
    int sampleSize = rp_audio_cb_sample_size;
    if (channels <= 0 || (sampleSize != 8 && sampleSize != 16 && sampleSize != 32)) return;
    size_t total = (size_t)frames * (size_t)channels;
    for (unsigned int frame = 0; frame < frames; frame++) {
        for (int channel = 0; channel < channels; channel++) {
            size_t index = (size_t)frame * (size_t)channels + (size_t)channel;
            if (index >= total) return;
            float sample = rp_audio_read_sample(buffer, index, sampleSize);
            float processed = fn((uint32_t)frame, (uint32_t)channel, sample);
            if (processed != processed) processed = 0.0f;
            rp_audio_write_sample(buffer, index, sampleSize, processed);
        }
    }
}

int rp_audio_stream_callback_install(AudioStream stream, RpAudioSampleCallback callback) {
    if (callback == NULL) return 0;
    if (!IsAudioStreamValid(stream)) return 0;
    if (stream.sampleSize != 8 && stream.sampleSize != 16 && stream.sampleSize != 32) return 0;
    if (stream.channels <= 0 || stream.channels > 8) return 0;
    bool expected = false;
    if (!atomic_compare_exchange_strong(&rp_audio_cb_active, &expected, true)) return 0;
    atomic_store(&rp_audio_cb_fn, callback);
    rp_audio_cb_sample_size = (int)stream.sampleSize;
    rp_audio_cb_channels = (int)stream.channels;
    SetAudioStreamCallback(stream, rp_audio_stream_trampoline);
    return 1;
}

void rp_audio_stream_callback_clear(AudioStream stream) {
    if (atomic_exchange(&rp_audio_cb_active, false)) {
        if (IsAudioStreamValid(stream)) SetAudioStreamCallback(stream, NULL);
        atomic_store(&rp_audio_cb_fn, NULL);
        rp_audio_cb_sample_size = 0;
        rp_audio_cb_channels = 0;
    }
}

// ---------------------------------------------------------------------------
// Opaque image registry. PenguScript shares handles through an immutable
// shared<ImageState>; mutable state (the Image struct) lives here and is
// identified by an opaque integer. Thus two copies of the handle see the
// same mutations without exposing raw pointers.
// ---------------------------------------------------------------------------

typedef struct RpImageEntry {
    uint64_t id;
    Image image;
} RpImageEntry;

static rp_mutex_t rp_image_mutex = RP_MUTEX_INITIALIZER;
static RpImageEntry *rp_images = NULL;
static size_t rp_image_count = 0;
static size_t rp_image_capacity = 0;
static uint64_t rp_image_next_id = 1;

static RpImageEntry *rp_image_find_locked(uint64_t id) {
    if (id == 0) return NULL;
    for (size_t i = 0; i < rp_image_count; i++) {
        if (rp_images[i].id == id) return &rp_images[i];
    }
    return NULL;
}

uint64_t rp_image_register(Image image) {
    rp_mutex_lock(&rp_image_mutex);
    if (rp_image_count == rp_image_capacity) {
        size_t new_item = rp_image_capacity == 0 ? 16 : rp_image_capacity * 2;
        RpImageEntry *tmp = (RpImageEntry *)realloc(rp_images, new_item * sizeof(RpImageEntry));
        if (tmp == NULL) {
            rp_mutex_unlock(&rp_image_mutex);
            if (IsImageValid(image)) UnloadImage(image);
            return 0;
        }
        rp_images = tmp;
        rp_image_capacity = new_item;
    }
    uint64_t id = rp_image_next_id++;
    if (rp_image_next_id == 0) rp_image_next_id = 1;
    rp_images[rp_image_count].id = id;
    rp_images[rp_image_count].image = image;
    rp_image_count++;
    rp_mutex_unlock(&rp_image_mutex);
    return id;
}

Image rp_image_get(uint64_t id) {
    Image none = { 0 };
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(id);
    Image copy = entry != NULL ? entry->image : none;
    rp_mutex_unlock(&rp_image_mutex);
    return copy;
}

int rp_image_valid(uint64_t id) {
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(id);
    int ok = entry != NULL && IsImageValid(entry->image);
    rp_mutex_unlock(&rp_image_mutex);
    return ok;
}

int rp_image_width(uint64_t id) {
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(id);
    int value = entry != NULL ? entry->image.width : 0;
    rp_mutex_unlock(&rp_image_mutex);
    return value;
}

int rp_image_height(uint64_t id) {
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(id);
    int value = entry != NULL ? entry->image.height : 0;
    rp_mutex_unlock(&rp_image_mutex);
    return value;
}

int rp_image_format(uint64_t id) {
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(id);
    int value = entry != NULL ? entry->image.format : 0;
    rp_mutex_unlock(&rp_image_mutex);
    return value;
}

uint64_t rp_image_duplicate(uint64_t id) {
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(id);
    Image copy = { 0 };
    if (entry != NULL && IsImageValid(entry->image)) copy = ImageCopy(entry->image);
    rp_mutex_unlock(&rp_image_mutex);
    if (!IsImageValid(copy)) return 0;
    return rp_image_register(copy);
}

Image rp_image_copy_value(uint64_t id) {
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(id);
    Image copy = { 0 };
    if (entry != NULL && IsImageValid(entry->image)) copy = ImageCopy(entry->image);
    rp_mutex_unlock(&rp_image_mutex);
    return copy;
}

int rp_image_commit(uint64_t id, Image new_item) {
    if (!IsImageValid(new_item)) return 0;
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(id);
    if (entry == NULL) {
        rp_mutex_unlock(&rp_image_mutex);
        UnloadImage(new_item);
        return 0;
    }
    if (IsImageValid(entry->image)) UnloadImage(entry->image);
    entry->image = new_item;
    rp_mutex_unlock(&rp_image_mutex);
    return 1;
}

void rp_image_release(uint64_t id) {
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(id);
    if (entry != NULL) {
        if (IsImageValid(entry->image)) UnloadImage(entry->image);
        *entry = rp_images[rp_image_count - 1];
        rp_image_count--;
    }
    rp_mutex_unlock(&rp_image_mutex);
}

int rp_update_texture_from_image(Texture2D texture, uint64_t image_id) {
    if (!IsTextureValid(texture)) return 0;
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(image_id);
    int ok = 0;
    if (entry != NULL && IsImageValid(entry->image) && entry->image.data != NULL &&
        entry->image.width == texture.width && entry->image.height == texture.height &&
        entry->image.format == texture.format) {
        UpdateTexture(texture, entry->image.data);
        ok = 1;
    }
    rp_mutex_unlock(&rp_image_mutex);
    return ok;
}

// ---------------------------------------------------------------------------
// Opaque material and model registries (same reason as images:
// mutable state cannot live in an immutable shared<MaterialState>).
// ---------------------------------------------------------------------------

typedef struct RpMaterialEntry {
    uint64_t id;
    Material material;
} RpMaterialEntry;

static rp_mutex_t rp_material_mutex = RP_MUTEX_INITIALIZER;
static RpMaterialEntry *rp_materials = NULL;
static size_t rp_material_count = 0;
static size_t rp_material_capacity = 0;
static uint64_t rp_material_next_id = 1;

static RpMaterialEntry *rp_material_find_locked(uint64_t id) {
    if (id == 0) return NULL;
    for (size_t i = 0; i < rp_material_count; i++) {
        if (rp_materials[i].id == id) return &rp_materials[i];
    }
    return NULL;
}

uint64_t rp_material_register(Material material) {
    rp_mutex_lock(&rp_material_mutex);
    if (rp_material_count == rp_material_capacity) {
        size_t new_item = rp_material_capacity == 0 ? 8 : rp_material_capacity * 2;
        RpMaterialEntry *tmp = (RpMaterialEntry *)realloc(rp_materials, new_item * sizeof(RpMaterialEntry));
        if (tmp == NULL) {
            rp_mutex_unlock(&rp_material_mutex);
            if (IsMaterialValid(material)) UnloadMaterial(material);
            return 0;
        }
        rp_materials = tmp;
        rp_material_capacity = new_item;
    }
    uint64_t id = rp_material_next_id++;
    if (rp_material_next_id == 0) rp_material_next_id = 1;
    rp_materials[rp_material_count].id = id;
    rp_materials[rp_material_count].material = material;
    rp_material_count++;
    rp_mutex_unlock(&rp_material_mutex);
    return id;
}

Material rp_material_get(uint64_t id) {
    Material none = { 0 };
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    Material copy = entry != NULL ? entry->material : none;
    rp_mutex_unlock(&rp_material_mutex);
    return copy;
}

int rp_material_valid(uint64_t id) {
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    int ok = entry != NULL && IsMaterialValid(entry->material);
    rp_mutex_unlock(&rp_material_mutex);
    return ok;
}

int rp_material_maps_valid(uint64_t id) {
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    int ok = entry != NULL && entry->material.maps != NULL;
    rp_mutex_unlock(&rp_material_mutex);
    return ok;
}

void rp_material_set_texture(uint64_t id, int mapType, Texture2D texture) {
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    if (entry != NULL && entry->material.maps != NULL && mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT)
        entry->material.maps[mapType].texture = texture;
    rp_mutex_unlock(&rp_material_mutex);
}

void rp_material_set_color(uint64_t id, int mapType, Color color) {
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    if (entry != NULL && entry->material.maps != NULL && mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT)
        entry->material.maps[mapType].color = color;
    rp_mutex_unlock(&rp_material_mutex);
}

Color rp_material_get_color(uint64_t id, int mapType) {
    Color none = { 0, 0, 0, 0 };
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    Color result = none;
    if (entry != NULL && entry->material.maps != NULL && mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT)
        result = entry->material.maps[mapType].color;
    rp_mutex_unlock(&rp_material_mutex);
    return result;
}

void rp_material_set_value(uint64_t id, int mapType, float value) {
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    if (entry != NULL && entry->material.maps != NULL && mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT)
        entry->material.maps[mapType].value = value;
    rp_mutex_unlock(&rp_material_mutex);
}

float rp_material_get_value(uint64_t id, int mapType) {
    float result = 0.0f;
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    if (entry != NULL && entry->material.maps != NULL && mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT)
        result = entry->material.maps[mapType].value;
    rp_mutex_unlock(&rp_material_mutex);
    return result;
}

void rp_material_set_param(uint64_t id, int index, float value) {
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    if (entry != NULL && index >= 0 && index < RP_MATERIAL_PARAM_COUNT)
        entry->material.params[index] = value;
    rp_mutex_unlock(&rp_material_mutex);
}

float rp_material_get_param(uint64_t id, int index) {
    float result = 0.0f;
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    if (entry != NULL && index >= 0 && index < RP_MATERIAL_PARAM_COUNT)
        result = entry->material.params[index];
    rp_mutex_unlock(&rp_material_mutex);
    return result;
}

static void rp_material_detach_owned(Material *material) {
    if (material == NULL) return;
    // Maps and shader belong to PenguScript handles; UnloadMaterial
    // should only free the material's maps array.
    material->shader.id = rlGetShaderIdDefault();
    if (material->maps != NULL) {
        for (int i = 0; i < RP_MATERIAL_MAP_COUNT; i++) {
            material->maps[i].texture.id = rlGetTextureIdDefault();
        }
    }
}

void rp_material_release(uint64_t id) {
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    if (entry != NULL) {
        if (IsMaterialValid(entry->material)) {
            rp_material_detach_owned(&entry->material);
            UnloadMaterial(entry->material);
        }
        *entry = rp_materials[rp_material_count - 1];
        rp_material_count--;
    }
    rp_mutex_unlock(&rp_material_mutex);
}

typedef struct RpModelEntry {
    uint64_t id;
    Model model;
    Shader *defaultShaders;
    int defaultShaderCount;
} RpModelEntry;

static rp_mutex_t rp_model_mutex = RP_MUTEX_INITIALIZER;
static RpModelEntry *rp_models = NULL;
static size_t rp_model_count = 0;
static size_t rp_model_capacity = 0;
static uint64_t rp_model_next_id = 1;

static RpModelEntry *rp_model_find_locked(uint64_t id) {
    if (id == 0) return NULL;
    for (size_t i = 0; i < rp_model_count; i++) {
        if (rp_models[i].id == id) return &rp_models[i];
    }
    return NULL;
}

uint64_t rp_model_register(Model model) {
    rp_mutex_lock(&rp_model_mutex);
    if (rp_model_count == rp_model_capacity) {
        size_t new_item = rp_model_capacity == 0 ? 8 : rp_model_capacity * 2;
        RpModelEntry *tmp = (RpModelEntry *)realloc(rp_models, new_item * sizeof(RpModelEntry));
        if (tmp == NULL) {
            rp_mutex_unlock(&rp_model_mutex);
            if (IsModelValid(model)) UnloadModel(model);
            return 0;
        }
        rp_models = tmp;
        rp_model_capacity = new_item;
    }
    uint64_t id = rp_model_next_id++;
    if (rp_model_next_id == 0) rp_model_next_id = 1;
    rp_models[rp_model_count].id = id;
    rp_models[rp_model_count].model = model;
    rp_models[rp_model_count].defaultShaders = NULL;
    rp_models[rp_model_count].defaultShaderCount = 0;
    if (model.materials != NULL && model.materialCount > 0) {
        Shader *copy = (Shader *)malloc((size_t)model.materialCount * sizeof(Shader));
        if (copy != NULL) {
            for (int i = 0; i < model.materialCount; i++) copy[i] = model.materials[i].shader;
            rp_models[rp_model_count].defaultShaders = copy;
            rp_models[rp_model_count].defaultShaderCount = model.materialCount;
        }
    }
    rp_model_count++;
    rp_mutex_unlock(&rp_model_mutex);
    return id;
}

Model rp_model_get(uint64_t id) {
    Model none = { 0 };
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    Model copy = entry != NULL ? entry->model : none;
    rp_mutex_unlock(&rp_model_mutex);
    return copy;
}

int rp_model_valid(uint64_t id) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int ok = entry != NULL && IsModelValid(entry->model);
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

int rp_model_mesh_count(uint64_t id) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int n = entry != NULL ? entry->model.meshCount : 0;
    rp_mutex_unlock(&rp_model_mutex);
    return n;
}

int rp_model_material_count(uint64_t id) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int n = entry != NULL ? entry->model.materialCount : 0;
    rp_mutex_unlock(&rp_model_mutex);
    return n;
}

BoundingBox rp_model_bounding_box(uint64_t id) {
    BoundingBox none = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f } };
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    BoundingBox box = entry != NULL ? GetModelBoundingBox(entry->model) : none;
    rp_mutex_unlock(&rp_model_mutex);
    return box;
}

int rp_model_set_texture(uint64_t id, int materialId, int mapType, Texture2D texture) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int ok = 0;
    if (entry != NULL && entry->model.materials != NULL && materialId >= 0 && materialId < entry->model.materialCount &&
        mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT) {
        SetMaterialTexture(&entry->model.materials[materialId], mapType, texture);
        ok = 1;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

int rp_model_set_color(uint64_t id, int materialId, int mapType, Color color) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int ok = 0;
    if (entry != NULL && entry->model.materials != NULL && materialId >= 0 && materialId < entry->model.materialCount &&
        mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT) {
        entry->model.materials[materialId].maps[mapType].color = color;
        ok = 1;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

int rp_model_set_value(uint64_t id, int materialId, int mapType, float value) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int ok = 0;
    if (entry != NULL && entry->model.materials != NULL && materialId >= 0 && materialId < entry->model.materialCount &&
        mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT) {
        entry->model.materials[materialId].maps[mapType].value = value;
        ok = 1;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

int rp_model_set_param(uint64_t id, int materialId, int index, float value) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int ok = 0;
    if (entry != NULL && entry->model.materials != NULL && materialId >= 0 && materialId < entry->model.materialCount &&
        index >= 0 && index < RP_MATERIAL_PARAM_COUNT) {
        entry->model.materials[materialId].params[index] = value;
        ok = 1;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

int rp_model_set_mesh_material(uint64_t id, int meshId, int materialId) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int ok = 0;
    if (entry != NULL && entry->model.meshMaterial != NULL && meshId >= 0 && meshId < entry->model.meshCount &&
        materialId >= 0 && materialId < entry->model.materialCount) {
        SetModelMeshMaterial(&entry->model, meshId, materialId);
        ok = 1;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

void rp_model_release(uint64_t id) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    if (entry != NULL) {
        if (IsModelValid(entry->model)) {
            for (int i = 0; i < entry->model.materialCount; i++) {
                rp_material_detach_owned(&entry->model.materials[i]);
            }
            UnloadModel(entry->model);
        }
        free(entry->defaultShaders);
        *entry = rp_models[rp_model_count - 1];
        rp_model_count--;
    }
    rp_mutex_unlock(&rp_model_mutex);
}

// ---------------------------------------------------------------------------
// Configured window and 2D/blend/scissor guards
// ---------------------------------------------------------------------------

int rp_window_open_config(int width, int height, const char *title, unsigned int flags, int exitKey) {
    if (width <= 0 || height <= 0 || title == NULL) return 0;
    if (flags != 0) SetConfigFlags(flags);
    if (exitKey >= 0) SetExitKey(exitKey);
    return rp_window_open(width, height, title);
}

// Opens a window using the platform's native display size. On Android,
// raylib treats InitWindow(0, 0, title) as "use the real display size", which
// avoids the upscaling path whose scissor rectangles are not transformed.
// Returns 0 on platforms without native-size support.
int rp_window_open_native_config(const char *title, unsigned int flags, int exitKey) {
#if defined(__ANDROID__)
    if (title == NULL) return 0;
    if (flags != 0) SetConfigFlags(flags);
    if (exitKey >= 0) SetExitKey(exitKey);
    bool expected = false;
    if (!atomic_compare_exchange_strong(&rp_window_active, &expected, true)) return 0;
    InitWindow(0, 0, title);
    if (!IsWindowReady()) {
        atomic_store(&rp_window_active, false);
        return 0;
    }
    return 1;
#else
    (void)title;
    (void)flags;
    (void)exitKey;
    return 0;
#endif
}

static atomic_bool rp_mode2d_active = false;
static atomic_bool rp_blend_active = false;
static atomic_bool rp_scissor_active = false;

int rp_mode2d_begin(Camera2D camera) {
    if (!atomic_load(&rp_frame_active)) return 0;
    if (!rp_begin_exclusive(&rp_mode2d_active)) return 0;
    BeginMode2D(camera);
    return 1;
}

void rp_mode2d_end(void) {
    if (atomic_exchange(&rp_mode2d_active, false)) EndMode2D();
}

int rp_blend_begin(int mode) {
    if (!atomic_load(&rp_frame_active)) return 0;
    if (mode < 0 || mode > 5) return 0;
    if (!rp_begin_exclusive(&rp_blend_active)) return 0;
    BeginBlendMode(mode);
    return 1;
}

void rp_blend_end(void) {
    if (atomic_exchange(&rp_blend_active, false)) EndBlendMode();
}

int rp_scissor_begin(int x, int y, int width, int height) {
    if (!atomic_load(&rp_frame_active)) return 0;
    if (width <= 0 || height <= 0) return 0;
    if (!rp_begin_exclusive(&rp_scissor_active)) return 0;
    BeginScissorMode(x, y, width, height);
    return 1;
}

void rp_scissor_end(void) {
    if (atomic_exchange(&rp_scissor_active, false)) EndScissorMode();
}

// Image clipboard using the opaque image registry.
int rp_clipboard_set_image(uint64_t image_id) {
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(image_id);
    int ok = 0;
    if (entry != NULL && IsImageValid(entry->image)) {
        ok = SetClipboardImage(entry->image) ? 1 : 0;
    }
    rp_mutex_unlock(&rp_image_mutex);
    return ok;
}

uint64_t rp_clipboard_get_image(void) {
    Image image = GetClipboardImage();
    if (!IsImageValid(image)) return 0;
    return rp_image_register(image);
}

int rp_update_texture_rec_from_image(Texture2D texture, Rectangle rec, uint64_t image_id, int srcX, int srcY) {
    if (!IsTextureValid(texture)) return 0;
    if (rec.width <= 0 || rec.height <= 0) return 0;
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(image_id);
    int ok = 0;
    if (entry != NULL && IsImageValid(entry->image) && entry->image.data != NULL &&
        entry->image.format == texture.format) {
        int w = (int)rec.width;
        int h = (int)rec.height;
        if (srcX >= 0 && srcY >= 0 && srcX + w <= entry->image.width && srcY + h <= entry->image.height) {
            int bpp = GetPixelDataSize(1, 1, entry->image.format);
            if (bpp > 0) {
                unsigned char *pixels = (unsigned char *)malloc((size_t)w * (size_t)h * (size_t)bpp);
                if (pixels != NULL) {
                    size_t row = (size_t)w * (size_t)bpp;
                    for (int y = 0; y < h; y++) {
                        memcpy(pixels + (size_t)y * row,
                               (unsigned char *)entry->image.data + ((size_t)(srcY + y) * (size_t)entry->image.width + (size_t)srcX) * (size_t)bpp,
                               row);
                    }
                    UpdateTextureRec(texture, rec, pixels);
                    free(pixels);
                    ok = 1;
                }
            }
        }
    }
    rp_mutex_unlock(&rp_image_mutex);
    return ok;
}

void rp_material_set_shader(uint64_t id, Shader shader) {
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    if (entry != NULL && entry->material.maps != NULL) entry->material.shader = shader;
    rp_mutex_unlock(&rp_material_mutex);
}

int rp_model_set_shader(uint64_t id, int materialId, Shader shader) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int ok = 0;
    if (entry != NULL && entry->model.materials != NULL &&
        materialId >= 0 && materialId < entry->model.materialCount) {
        entry->model.materials[materialId].shader = shader;
        ok = 1;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

int rp_model_generate_tangents(uint64_t id, int meshId) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int ok = 0;
    if (entry != NULL && entry->model.meshes != NULL &&
        meshId >= 0 && meshId < entry->model.meshCount) {
        GenMeshTangents(&entry->model.meshes[meshId]);
        ok = 1;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

int rp_mesh_update_buffer(Mesh mesh, int index, const char *data, size_t dataLen, int offset) {
    if (data == NULL || dataLen == 0 || dataLen > (size_t)INT_MAX) return 0;
    if (offset < 0) return 0;
    if (index < 0 || index > 8) return 0;
    UpdateMeshBuffer(mesh, index, (const void *)data, (int)dataLen, offset);
    return 1;
}

int rp_window_set_icon(uint64_t image_id) {
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(image_id);
    int ok = 0;
    if (entry != NULL && IsImageValid(entry->image)) {
        SetWindowIcon(entry->image);
        ok = 1;
    }
    rp_mutex_unlock(&rp_image_mutex);
    return ok;
}

// ---------------------------------------------------------------------------
// Model animations: RAII registry over LoadModelAnimations.
// ---------------------------------------------------------------------------

typedef struct RpAnimSetEntry {
    uint64_t id;
    ModelAnimation *animations;
    int count;
} RpAnimSetEntry;

static rp_mutex_t rp_anim_mutex = RP_MUTEX_INITIALIZER;
static RpAnimSetEntry *rp_anim_sets = NULL;
static size_t rp_anim_count = 0;
static size_t rp_anim_capacity = 0;
static uint64_t rp_anim_next_id = 1;

static RpAnimSetEntry *rp_anim_find_locked(uint64_t id) {
    if (id == 0) return NULL;
    for (size_t i = 0; i < rp_anim_count; i++) {
        if (rp_anim_sets[i].id == id) return &rp_anim_sets[i];
    }
    return NULL;
}

uint64_t rp_model_animations_load(const char *fileName) {
    if (fileName == NULL) return 0;
    int count = 0;
    ModelAnimation *animations = LoadModelAnimations(fileName, &count);
    if (animations == NULL || count <= 0) return 0;
    rp_mutex_lock(&rp_anim_mutex);
    if (rp_anim_count == rp_anim_capacity) {
        size_t new_item = rp_anim_capacity == 0 ? 4 : rp_anim_capacity * 2;
        RpAnimSetEntry *tmp = (RpAnimSetEntry *)realloc(rp_anim_sets, new_item * sizeof(RpAnimSetEntry));
        if (tmp == NULL) {
            rp_mutex_unlock(&rp_anim_mutex);
            UnloadModelAnimations(animations, count);
            return 0;
        }
        rp_anim_sets = tmp;
        rp_anim_capacity = new_item;
    }
    uint64_t id = rp_anim_next_id++;
    if (rp_anim_next_id == 0) rp_anim_next_id = 1;
    rp_anim_sets[rp_anim_count].id = id;
    rp_anim_sets[rp_anim_count].animations = animations;
    rp_anim_sets[rp_anim_count].count = count;
    rp_anim_count++;
    rp_mutex_unlock(&rp_anim_mutex);
    return id;
}

void rp_model_animations_release(uint64_t id) {
    rp_mutex_lock(&rp_anim_mutex);
    RpAnimSetEntry *entry = rp_anim_find_locked(id);
    if (entry != NULL) {
        UnloadModelAnimations(entry->animations, entry->count);
        *entry = rp_anim_sets[rp_anim_count - 1];
        rp_anim_count--;
    }
    rp_mutex_unlock(&rp_anim_mutex);
}

int rp_model_animations_count(uint64_t id) {
    rp_mutex_lock(&rp_anim_mutex);
    RpAnimSetEntry *entry = rp_anim_find_locked(id);
    int n = entry != NULL ? entry->count : 0;
    rp_mutex_unlock(&rp_anim_mutex);
    return n;
}

int rp_model_animations_name(uint64_t id, int index, char *buffer, size_t bufferLen) {
    if (buffer == NULL || bufferLen == 0) return 0;
    buffer[0] = '\0';
    rp_mutex_lock(&rp_anim_mutex);
    RpAnimSetEntry *entry = rp_anim_find_locked(id);
    int ok = 0;
    if (entry != NULL && index >= 0 && index < entry->count) {
        snprintf(buffer, bufferLen, "%.31s", entry->animations[index].name);
        buffer[bufferLen - 1] = '\0';
        ok = 1;
    }
    rp_mutex_unlock(&rp_anim_mutex);
    return ok;
}

int rp_model_animations_bone_count(uint64_t id, int index) {
    rp_mutex_lock(&rp_anim_mutex);
    RpAnimSetEntry *entry = rp_anim_find_locked(id);
    int n = 0;
    if (entry != NULL && index >= 0 && index < entry->count) n = (int)entry->animations[index].boneCount;
    rp_mutex_unlock(&rp_anim_mutex);
    return n;
}

int rp_model_animations_keyframe_count(uint64_t id, int index) {
    rp_mutex_lock(&rp_anim_mutex);
    RpAnimSetEntry *entry = rp_anim_find_locked(id);
    int n = 0;
    if (entry != NULL && index >= 0 && index < entry->count) n = entry->animations[index].keyframeCount;
    rp_mutex_unlock(&rp_anim_mutex);
    return n;
}

int rp_model_animation_valid(uint64_t modelId, uint64_t animId, int index) {
    rp_mutex_lock(&rp_model_mutex);
    rp_mutex_lock(&rp_anim_mutex);
    RpModelEntry *model = rp_model_find_locked(modelId);
    RpAnimSetEntry *set = rp_anim_find_locked(animId);
    int ok = 0;
    if (model != NULL && set != NULL && index >= 0 && index < set->count && IsModelValid(model->model)) {
        ok = IsModelAnimationValid(model->model, set->animations[index]) ? 1 : 0;
    }
    rp_mutex_unlock(&rp_anim_mutex);
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

int rp_model_animation_update(uint64_t modelId, uint64_t animId, int index, float frame) {
    if (frame < 0.0f || frame != frame) return 0;
    rp_mutex_lock(&rp_model_mutex);
    rp_mutex_lock(&rp_anim_mutex);
    RpModelEntry *model = rp_model_find_locked(modelId);
    RpAnimSetEntry *set = rp_anim_find_locked(animId);
    int ok = 0;
    if (model != NULL && set != NULL && index >= 0 && index < set->count && IsModelValid(model->model) &&
        IsModelAnimationValid(model->model, set->animations[index])) {
        UpdateModelAnimation(model->model, set->animations[index], frame);
        ok = 1;
    }
    rp_mutex_unlock(&rp_anim_mutex);
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

int rp_model_animation_update_ex(uint64_t modelId, uint64_t animId, int indexA, float frameA,
                                 int indexB, float frameB, float blend) {
    if (frameA < 0.0f || frameB < 0.0f || frameA != frameA || frameB != frameB || blend != blend) return 0;
    if (blend < 0.0f || blend > 1.0f) return 0;
    rp_mutex_lock(&rp_model_mutex);
    rp_mutex_lock(&rp_anim_mutex);
    RpModelEntry *model = rp_model_find_locked(modelId);
    RpAnimSetEntry *set = rp_anim_find_locked(animId);
    int ok = 0;
    if (model != NULL && set != NULL && indexA >= 0 && indexA < set->count && indexB >= 0 && indexB < set->count &&
        IsModelValid(model->model) &&
        IsModelAnimationValid(model->model, set->animations[indexA]) &&
        IsModelAnimationValid(model->model, set->animations[indexB])) {
        UpdateModelAnimationEx(model->model, set->animations[indexA], frameA,
                               set->animations[indexB], frameB, blend);
        ok = 1;
    }
    rp_mutex_unlock(&rp_anim_mutex);
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

// Stereo float32 PCM processors (raylib delivers the buffer mixed in
// float32 with the device's channels).
static atomic_bool rp_audio_proc_active = false;
static _Atomic(RpAudioSampleCallback) rp_audio_proc_fn = NULL;

static void rp_audio_processor_trampoline(void *buffer, unsigned int frames) {
    if (buffer == NULL) return;
    RpAudioSampleCallback fn = atomic_load(&rp_audio_proc_fn);
    if (fn == NULL) return;
    float *p = (float *)buffer;
    for (unsigned int frame = 0; frame < frames; frame++) {
        for (unsigned int channel = 0; channel < 2; channel++) {
            size_t index = (size_t)frame * 2u + channel;
            float sample = fn(frame, channel, p[index]);
            if (sample != sample) sample = 0.0f;
            if (sample > 1.0f) sample = 1.0f;
            if (sample < -1.0f) sample = -1.0f;
            p[index] = sample;
        }
    }
}

int rp_audio_stream_processor_install(AudioStream stream, RpAudioSampleCallback fn) {
    if (fn == NULL || !IsAudioStreamValid(stream)) return 0;
    bool expected = false;
    if (!atomic_compare_exchange_strong(&rp_audio_proc_active, &expected, true)) return 0;
    atomic_store(&rp_audio_proc_fn, fn);
    AttachAudioStreamProcessor(stream, rp_audio_processor_trampoline);
    return 1;
}

void rp_audio_stream_processor_clear(AudioStream stream) {
    if (atomic_exchange(&rp_audio_proc_active, false)) {
        if (IsAudioStreamValid(stream)) DetachAudioStreamProcessor(stream, rp_audio_processor_trampoline);
        atomic_store(&rp_audio_proc_fn, NULL);
    }
}

int rp_audio_mixed_processor_install(RpAudioSampleCallback fn) {
    if (fn == NULL) return 0;
    bool expected = false;
    if (!atomic_compare_exchange_strong(&rp_audio_proc_active, &expected, true)) return 0;
    atomic_store(&rp_audio_proc_fn, fn);
    AttachAudioMixedProcessor(rp_audio_processor_trampoline);
    return 1;
}

void rp_audio_mixed_processor_clear(void) {
    if (atomic_exchange(&rp_audio_proc_active, false)) {
        DetachAudioMixedProcessor(rp_audio_processor_trampoline);
        atomic_store(&rp_audio_proc_fn, NULL);
    }
}

typedef bool (*RpSaveTextCallback)(const char *, const char *);
static atomic_bool rp_save_text_active = false;
static _Atomic(RpSaveTextCallback) rp_save_text_fn = NULL;

static bool rp_save_text_trampoline(const char *fileName, const char *text) {
    RpSaveTextCallback fn = atomic_load(&rp_save_text_fn);
    if (fn == NULL) return false;
    return fn(fileName != NULL ? fileName : "", text != NULL ? text : "");
}

int rp_save_file_text_callback_install(RpSaveTextCallback fn) {
    if (fn == NULL) return 0;
    bool expected = false;
    if (!atomic_compare_exchange_strong(&rp_save_text_active, &expected, true)) return 0;
    atomic_store(&rp_save_text_fn, fn);
    SetSaveFileTextCallback(rp_save_text_trampoline);
    return 1;
}

void rp_save_file_text_callback_clear(void) {
    if (atomic_exchange(&rp_save_text_active, false)) {
        SetSaveFileTextCallback(NULL);
        atomic_store(&rp_save_text_fn, NULL);
    }
}

// ---------------------------------------------------------------------------
// Shaders: typed uniform arrays.
// ---------------------------------------------------------------------------

int rp_shader_set_array_float(Shader shader, int locIndex, const float *values, int count) {
    if (!IsShaderValid(shader) || locIndex < 0 || values == NULL || count <= 0) return 0;
    SetShaderValueV(shader, locIndex, values, SHADER_UNIFORM_FLOAT, count);
    return 1;
}

int rp_shader_set_array_int(Shader shader, int locIndex, const int *values, int count) {
    if (!IsShaderValid(shader) || locIndex < 0 || values == NULL || count <= 0) return 0;
    SetShaderValueV(shader, locIndex, values, SHADER_UNIFORM_INT, count);
    return 1;
}

int rp_shader_set_array_vec2(Shader shader, int locIndex, const Vector2 *values, int count) {
    if (!IsShaderValid(shader) || locIndex < 0 || values == NULL || count <= 0) return 0;
    SetShaderValueV(shader, locIndex, values, SHADER_UNIFORM_VEC2, count);
    return 1;
}

int rp_shader_set_array_vec3(Shader shader, int locIndex, const Vector3 *values, int count) {
    if (!IsShaderValid(shader) || locIndex < 0 || values == NULL || count <= 0) return 0;
    SetShaderValueV(shader, locIndex, values, SHADER_UNIFORM_VEC3, count);
    return 1;
}

int rp_shader_set_array_vec4(Shader shader, int locIndex, const Vector4 *values, int count) {
    if (!IsShaderValid(shader) || locIndex < 0 || values == NULL || count <= 0) return 0;
    SetShaderValueV(shader, locIndex, values, SHADER_UNIFORM_VEC4, count);
    return 1;
}

void rp_draw_mesh_instanced(Mesh mesh, Material material, const Matrix *transforms, int instances) {
    if (transforms == NULL || instances <= 0) return;
    DrawMeshInstanced(mesh, material, transforms, instances);
}

// ---------------------------------------------------------------------------
// Access to color arrays and image bytes without exposing pointers to Pengu.
// ---------------------------------------------------------------------------

Color rp_color_array_get(const Color *colors, int index) {
    Color none = { 0, 0, 0, 0 };
    if (colors == NULL || index < 0) return none;
    return colors[index];
}

uint8_t rp_byte_array_get(const uint8_t *data, int index) {
    if (data == NULL || index < 0) return 0;
    return data[index];
}

int rp_image_colors_to_buffer(uint64_t id, Color *out, int capacity) {
    if (out == NULL || capacity <= 0) return 0;
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(id);
    int count = 0;
    if (entry != NULL && IsImageValid(entry->image) && entry->image.data != NULL) {
        int total = entry->image.width * entry->image.height;
        if (total > capacity) total = capacity;
        Color *colors = LoadImageColors(entry->image);
        if (colors != NULL) {
            memcpy(out, colors, (size_t)total * sizeof(Color));
            count = total;
            UnloadImageColors(colors);
        }
    }
    rp_mutex_unlock(&rp_image_mutex);
    return count;
}

Color rp_image_color_at(uint64_t id, int index) {
    Color none = { 0, 0, 0, 0 };
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(id);
    Color result = none;
    if (entry != NULL && IsImageValid(entry->image) && entry->image.data != NULL && index >= 0) {
        int total = entry->image.width * entry->image.height;
        if (index < total) {
            int x = index % entry->image.width;
            int y = index / entry->image.width;
            result = GetImageColor(entry->image, x, y);
        }
    }
    rp_mutex_unlock(&rp_image_mutex);
    return result;
}

// Monotonic clock and wait independent of GLFW: raylib's GetTime/WaitTime
// use glfwGetTime() and remain frozen if no window is initialized.
double rp_time_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1000000000.0;
}

void rp_wait_seconds(double seconds) {
    if (!(seconds >= 0.0) || seconds > 3600.0) return;
    struct timespec req;
    req.tv_sec = (time_t)seconds;
    req.tv_nsec = (long)((seconds - (double)req.tv_sec) * 1000000000.0);
    if (req.tv_nsec < 0) req.tv_nsec = 0;
    if (req.tv_nsec >= 1000000000L) { req.tv_sec += 1; req.tv_nsec -= 1000000000L; }
    struct timespec rem = req;
    while (nanosleep(&rem, &rem) == -1 && rem.tv_sec >= 0) {
        if (rem.tv_sec == 0 && rem.tv_nsec == 0) break;
    }
}

void rp_free_text(char *text) {
    free(text);
}

void rp_free_bytes(uint8_t *data) {
    free(data);
}


int rp_int_array_get(const int *data, int index) {
    if (data == NULL || index < 0) return 0;
    return data[index];
}

uint32_t rp_u32_array_get(const uint32_t *data, int index) {
    if (data == NULL || index < 0) return 0;
    return data[index];
}

int rp_path_list_count(FilePathList list) {
    return (int)list.count;
}

int rp_path_list_path(FilePathList list, int index, char *buffer, size_t bufferLen) {
    if (buffer == NULL || bufferLen == 0) return 0;
    buffer[0] = '\0';
    if (index < 0 || (unsigned int)index >= list.count || list.paths == NULL) return 0;
    snprintf(buffer, bufferLen, "%s", list.paths[index]);
    buffer[bufferLen - 1] = '\0';
    return 1;
}


int rp_save_storage_value(unsigned int position, int value) {
    unsigned int count = position + 1u;
    if (count > 4096u) return 0;
    unsigned char data[4096 * 4];
    memset(data, 0, sizeof(data));
    FILE *file = fopen("storage.data", "rb");
    size_t size = 0;
    if (file != NULL) {
        size = fread(data, 1, sizeof(data), file);
        fclose(file);
    }
    size_t needed = (size_t)count * 4u;
    if (size < needed) size = needed;
    if (size > sizeof(data)) size = sizeof(data);
    uint32_t raw = (uint32_t)value;
    size_t offset = (size_t)position * 4u;
    data[offset + 0] = (unsigned char)(raw & 0xffu);
    data[offset + 1] = (unsigned char)((raw >> 8) & 0xffu);
    data[offset + 2] = (unsigned char)((raw >> 16) & 0xffu);
    data[offset + 3] = (unsigned char)((raw >> 24) & 0xffu);
    file = fopen("storage.data", "wb");
    if (file == NULL) return 0;
    size_t written = fwrite(data, 1, size, file);
    fclose(file);
    return written == size ? 1 : 0;
}

int rp_load_storage_value(unsigned int position) {
    if (position >= 4096u) return 0;
    unsigned char data[4];
    FILE *file = fopen("storage.data", "rb");
    if (file == NULL) return 0;
    if (fseek(file, (long)((size_t)position * 4u), SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }
    size_t got = fread(data, 1, 4, file);
    fclose(file);
    if (got != 4) return 0;
    uint32_t raw = (uint32_t)data[0] | ((uint32_t)data[1] << 8) | ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
    return (int)raw;
}


static AutomationEventList rp_automation_list;
static int rp_automation_ready = 0;

int rp_automation_load(const char *fileName) {
    if (rp_automation_ready) UnloadAutomationEventList(rp_automation_list);
    rp_automation_ready = 0;
    rp_automation_list = LoadAutomationEventList((fileName != NULL && fileName[0] != '\0') ? fileName : NULL);
    if (rp_automation_list.events == NULL) return 0;
    rp_automation_ready = 1;
    SetAutomationEventList(&rp_automation_list);
    return 1;
}

void rp_automation_unload(void) {
    if (rp_automation_ready) {
        UnloadAutomationEventList(rp_automation_list);
        rp_automation_ready = 0;
    }
}

int rp_automation_count(void) {
    return rp_automation_ready ? (int)rp_automation_list.count : 0;
}

uint32_t rp_automation_event_frame(int index) {
    if (!rp_automation_ready || index < 0 || (unsigned int)index >= rp_automation_list.count) return 0;
    return rp_automation_list.events[index].frame;
}

uint32_t rp_automation_event_type(int index) {
    if (!rp_automation_ready || index < 0 || (unsigned int)index >= rp_automation_list.count) return 0;
    return rp_automation_list.events[index].type;
}

int rp_automation_event_param(int index, int param) {
    if (!rp_automation_ready || index < 0 || (unsigned int)index >= rp_automation_list.count || param < 0 || param >= 4) return 0;
    return rp_automation_list.events[index].params[param];
}

int rp_automation_play(int index) {
    if (!rp_automation_ready || index < 0 || (unsigned int)index >= rp_automation_list.count) return 0;
    PlayAutomationEvent(rp_automation_list.events[index]);
    return 1;
}

int rp_automation_export(const char *fileName) {
    if (!rp_automation_ready || fileName == NULL || fileName[0] == '\0') return 0;
    return ExportAutomationEventList(rp_automation_list, fileName) ? 1 : 0;
}

void rp_automation_set_base_frame(int frame) {
    SetAutomationEventBaseFrame(frame);
}

void rp_automation_start_recording(void) {
    StartAutomationEventRecording();
}

void rp_automation_stop_recording(void) {
    StopAutomationEventRecording();
}

static VrStereoConfig rp_vr_config;
static VrDeviceInfo rp_vr_device;
static int rp_vr_ready = 0;
static int rp_vr_active = 0;

int rp_vr_load_oculus_cv1(void) {
    if (rp_vr_ready) UnloadVrStereoConfig(rp_vr_config);
    memset(&rp_vr_device, 0, sizeof(rp_vr_device));
    rp_vr_device.hResolution = 2160;
    rp_vr_device.vResolution = 1200;
    rp_vr_device.hScreenSize = 0.133793f;
    rp_vr_device.vScreenSize = 0.0669f;
    rp_vr_device.eyeToScreenDistance = 0.041f;
    rp_vr_device.lensSeparationDistance = 0.07f;
    rp_vr_device.interpupillaryDistance = 0.07f;
    rp_vr_device.lensDistortionValues[0] = 1.0f;
    rp_vr_device.lensDistortionValues[1] = 0.22f;
    rp_vr_device.lensDistortionValues[2] = 0.24f;
    rp_vr_device.lensDistortionValues[3] = 0.0f;
    rp_vr_device.chromaAbCorrection[0] = 0.996f;
    rp_vr_device.chromaAbCorrection[1] = -0.004f;
    rp_vr_device.chromaAbCorrection[2] = 1.014f;
    rp_vr_device.chromaAbCorrection[3] = 0.0f;
    rp_vr_config = LoadVrStereoConfig(rp_vr_device);
    rp_vr_ready = 1;
    return 1;
}

void rp_vr_unload(void) {
    if (rp_vr_ready) {
        UnloadVrStereoConfig(rp_vr_config);
        rp_vr_ready = 0;
    }
}

int rp_vr_begin(void) {
    if (!rp_vr_ready || rp_vr_active) return 0;
    rp_vr_active = 1;
    BeginVrStereoMode(rp_vr_config);
    return 1;
}

void rp_vr_end(void) {
    if (!rp_vr_active) return;
    EndVrStereoMode();
    rp_vr_active = 0;
}

Vector2 rp_vr_vec2(int which) {
    Vector2 zero = { 0.0f, 0.0f };
    if (!rp_vr_ready) return zero;
    const float *values = NULL;
    if (which == 0) values = rp_vr_config.leftLensCenter;
    else if (which == 1) values = rp_vr_config.rightLensCenter;
    else if (which == 2) values = rp_vr_config.leftScreenCenter;
    else if (which == 3) values = rp_vr_config.rightScreenCenter;
    else if (which == 4) values = rp_vr_config.scale;
    else if (which == 5) values = rp_vr_config.scaleIn;
    if (values == NULL) return zero;
    Vector2 result = { values[0], values[1] };
    return result;
}

Vector4 rp_vr_vec4(int which) {
    Vector4 result = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (which == 0) {
        result.x = rp_vr_device.lensDistortionValues[0];
        result.y = rp_vr_device.lensDistortionValues[1];
        result.z = rp_vr_device.lensDistortionValues[2];
        result.w = rp_vr_device.lensDistortionValues[3];
    } else if (which == 1) {
        result.x = rp_vr_device.chromaAbCorrection[0];
        result.y = rp_vr_device.chromaAbCorrection[1];
        result.z = rp_vr_device.chromaAbCorrection[2];
        result.w = rp_vr_device.chromaAbCorrection[3];
    }
    return result;
}


void rp_u32_hex(uint32_t value, char *buffer, size_t bufferLen) {
    if (buffer == NULL || bufferLen == 0) return;
    snprintf(buffer, bufferLen, "%08X", value);
    buffer[bufferLen - 1] = '\0';
}

// ---------------------------------------------------------------------------
// Shader locations, samplers, models and textures for shader examples
// ---------------------------------------------------------------------------

int rp_shader_set_location_array(Shader shader, int index, int loc) {
    if (!IsShaderValid(shader) || shader.locs == NULL || index < 0 || index > 29) return 0;
    shader.locs[index] = loc;
    return 1;
}

int rp_shader_get_location_array(Shader shader, int index) {
    if (!IsShaderValid(shader) || shader.locs == NULL || index < 0 || index > 29) return -1;
    return shader.locs[index];
}

int rp_shader_set_array_ivec3(Shader shader, int locIndex, const int *values, int count) {
    if (!IsShaderValid(shader) || locIndex < 0 || values == NULL || count <= 0) return 0;
    SetShaderValueV(shader, locIndex, values, SHADER_UNIFORM_IVEC3, count);
    return 1;
}

int rp_shader_set_sampler_unit(Shader shader, int locIndex, int textureUnit) {
    if (!IsShaderValid(shader) || locIndex < 0) return 0;
    SetShaderValue(shader, locIndex, &textureUnit, SHADER_UNIFORM_SAMPLER2D);
    return 1;
}

int rp_texture_generate_mipmaps(Texture2D texture) {
    if (!IsTextureValid(texture)) return 0;
    GenTextureMipmaps(&texture);
    return 1;
}

RenderTexture rp_depth_render_texture_load(int width, int height, int withColor) {
    RenderTexture target = { 0 };
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) return target;
    target.id = rlLoadFramebuffer();
    if (target.id == 0) return target;
    rlEnableFramebuffer(target.id);
    if (withColor != 0) {
        target.texture.id = rlLoadTexture(NULL, width, height, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1);
        target.texture.width = width;
        target.texture.height = height;
        target.texture.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
        target.texture.mipmaps = 1;
    }
    target.depth.id = rlLoadTextureDepth(width, height, false);
    target.depth.width = width;
    target.depth.height = height;
    target.depth.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    target.depth.mipmaps = 1;
    // Keep the viewport dimensions available even when there is no color attachment.
    target.texture.width = width;
    target.texture.height = height;
    int ok = target.depth.id != 0;
    if (ok && withColor != 0 && target.texture.id == 0) ok = 0;
    if (ok && withColor != 0) {
        rlFramebufferAttach(target.id, target.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0);
    }
    if (ok) {
        rlFramebufferAttach(target.id, target.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
        if (!rlFramebufferComplete(target.id)) ok = 0;
    }
    rlDisableFramebuffer();
    if (!ok) {
        if (target.depth.id != 0) rlUnloadTexture(target.depth.id);
        if (target.texture.id != 0) rlUnloadTexture(target.texture.id);
        rlUnloadFramebuffer(target.id);
        RenderTexture empty = { 0 };
        return empty;
    }
    return target;
}

void rp_depth_render_texture_unload(RenderTexture target) {
    if (target.id != 0) rlUnloadFramebuffer(target.id);
    if (target.texture.id != 0) rlUnloadTexture(target.texture.id);
    if (target.depth.id != 0) rlUnloadTexture(target.depth.id);
}

int rp_depth_render_texture_valid(RenderTexture target) {
    return target.id != 0 && target.depth.id != 0;
}

int rp_image_draw_pixel_direct(uint64_t id, int x, int y, Color color) {
    rp_mutex_lock(&rp_image_mutex);
    RpImageEntry *entry = rp_image_find_locked(id);
    int ok = 0;
    if (entry != NULL && IsImageValid(entry->image) && entry->image.data != NULL &&
        x >= 0 && y >= 0 && x < entry->image.width && y < entry->image.height) {
        ImageDrawPixel(&entry->image, x, y, color);
        ok = 1;
    }
    rp_mutex_unlock(&rp_image_mutex);
    return ok;
}

int rp_mesh_set_texcoords2(Mesh mesh, const Vector2 *coords, int count) {
    if (mesh.vaoId == 0 || coords == NULL || count <= 0) return 0;
    if (!rlEnableVertexArray(mesh.vaoId)) return 0;
    unsigned int vbo = rlLoadVertexBuffer(coords, count * (int)sizeof(Vector2), true);
    if (vbo == 0) {
        rlDisableVertexArray();
        return 0;
    }
    rlSetVertexAttribute(5, 2, RL_FLOAT, false, 0, 0);
    rlEnableVertexAttribute(5);
    rlDisableVertexArray();
    return 1;
}

int rp_model_set_transform(uint64_t id, Matrix transform) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int ok = 0;
    if (entry != NULL && IsModelValid(entry->model)) {
        entry->model.transform = transform;
        ok = 1;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

int rp_model_reset_shader(uint64_t id, int materialId) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int ok = 0;
    if (entry != NULL && entry->model.materials != NULL && entry->defaultShaders != NULL &&
        materialId >= 0 && materialId < entry->model.materialCount && materialId < entry->defaultShaderCount) {
        entry->model.materials[materialId].shader = entry->defaultShaders[materialId];
        ok = 1;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

int rp_model_get_map_texture(uint64_t id, int materialId, int mapType) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int ok = 0;
    if (entry != NULL && entry->model.materials != NULL && materialId >= 0 && materialId < entry->model.materialCount &&
        mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT && entry->model.materials[materialId].maps != NULL &&
        entry->model.materials[materialId].maps[mapType].texture.id != 0) {
        ok = 1;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

Texture2D rp_model_map_texture(uint64_t id, int materialId, int mapType) {
    Texture2D none = { 0 };
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    Texture2D result = none;
    if (entry != NULL && entry->model.materials != NULL && materialId >= 0 && materialId < entry->model.materialCount &&
        mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT && entry->model.materials[materialId].maps != NULL) {
        result = entry->model.materials[materialId].maps[mapType].texture;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return result;
}

float rp_model_map_value(uint64_t id, int materialId, int mapType) {
    float result = 0.0f;
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    if (entry != NULL && entry->model.materials != NULL && materialId >= 0 && materialId < entry->model.materialCount &&
        mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT && entry->model.materials[materialId].maps != NULL) {
        result = entry->model.materials[materialId].maps[mapType].value;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return result;
}

Color rp_model_map_color(uint64_t id, int materialId, int mapType) {
    Color result = { 0, 0, 0, 0 };
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    if (entry != NULL && entry->model.materials != NULL && materialId >= 0 && materialId < entry->model.materialCount &&
        mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT && entry->model.materials[materialId].maps != NULL) {
        result = entry->model.materials[materialId].maps[mapType].color;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return result;
}

int rp_model_set_map_filter(uint64_t id, int materialId, int mapType, int filter) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int ok = 0;
    if (entry != NULL && entry->model.materials != NULL && materialId >= 0 && materialId < entry->model.materialCount &&
        mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT && entry->model.materials[materialId].maps != NULL &&
        entry->model.materials[materialId].maps[mapType].texture.id != 0) {
        SetTextureFilter(entry->model.materials[materialId].maps[mapType].texture, filter);
        ok = 1;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

int rp_model_set_map_wrap(uint64_t id, int materialId, int mapType, int wrap) {
    rp_mutex_lock(&rp_model_mutex);
    RpModelEntry *entry = rp_model_find_locked(id);
    int ok = 0;
    if (entry != NULL && entry->model.materials != NULL && materialId >= 0 && materialId < entry->model.materialCount &&
        mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT && entry->model.materials[materialId].maps != NULL &&
        entry->model.materials[materialId].maps[mapType].texture.id != 0) {
        SetTextureWrap(entry->model.materials[materialId].maps[mapType].texture, wrap);
        ok = 1;
    }
    rp_mutex_unlock(&rp_model_mutex);
    return ok;
}

int rp_material_get_texture(uint64_t id, int mapType) {
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    int ok = 0;
    if (entry != NULL && IsMaterialValid(entry->material) && entry->material.maps != NULL &&
        mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT && entry->material.maps[mapType].texture.id != 0) {
        ok = 1;
    }
    rp_mutex_unlock(&rp_material_mutex);
    return ok;
}

Texture2D rp_material_map_texture(uint64_t id, int mapType) {
    Texture2D none = { 0 };
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    Texture2D result = none;
    if (entry != NULL && IsMaterialValid(entry->material) && entry->material.maps != NULL &&
        mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT) {
        result = entry->material.maps[mapType].texture;
    }
    rp_mutex_unlock(&rp_material_mutex);
    return result;
}

int rp_material_set_map_filter(uint64_t id, int mapType, int filter) {
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    int ok = 0;
    if (entry != NULL && IsMaterialValid(entry->material) && entry->material.maps != NULL &&
        mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT && entry->material.maps[mapType].texture.id != 0) {
        SetTextureFilter(entry->material.maps[mapType].texture, filter);
        ok = 1;
    }
    rp_mutex_unlock(&rp_material_mutex);
    return ok;
}

int rp_material_set_map_wrap(uint64_t id, int mapType, int wrap) {
    rp_mutex_lock(&rp_material_mutex);
    RpMaterialEntry *entry = rp_material_find_locked(id);
    int ok = 0;
    if (entry != NULL && IsMaterialValid(entry->material) && entry->material.maps != NULL &&
        mapType >= 0 && mapType < RP_MATERIAL_MAP_COUNT && entry->material.maps[mapType].texture.id != 0) {
        SetTextureWrap(entry->material.maps[mapType].texture, wrap);
        ok = 1;
    }
    rp_mutex_unlock(&rp_material_mutex);
    return ok;
}

Camera3D rp_camera_orbit(Camera3D camera, float angle) {
    Vector3 relative = Vector3Subtract(camera.position, camera.target);
    relative = Vector3RotateByAxisAngle(relative, (Vector3){ 0.0f, 1.0f, 0.0f }, angle);
    camera.position = Vector3Add(camera.target, relative);
    return camera;
}
