// Utilidades de la capa extendida de raylib-penguscript.
//
// La API pública de PenguScript no expone raw<T> ni unsafe: este shim mantiene
// los punteros temporales, los búferes acotados y los guards globales de
// ventana/audio en C. Solo se usan desde los wrappers seguros.
#include <limits.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
#include "raymath.h"
#include "rcamera.h"
#include "raygui.h"

#include <stddef.h>

// Comprobación ABI de LP64 Linux usada por los bindings generados. El C shim
// cruza estas estructuras por valor: si una cabecera cambia el layout, falla
// aquí en tiempo de compilación.
#if defined(__linux__) && defined(__x86_64__)
_Static_assert(sizeof(Image) == 24, "ABI Image");
_Static_assert(offsetof(Image, width) == 8 && offsetof(Image, height) == 12, "ABI Image campos");
_Static_assert(sizeof(Texture) == 20, "ABI Texture");
_Static_assert(offsetof(Texture, id) == 0 && offsetof(Texture, width) == 4, "ABI Texture campos");
_Static_assert(sizeof(Font) == 48, "ABI Font");
_Static_assert(offsetof(Font, texture) == 12 && offsetof(Font, recs) == 32 && offsetof(Font, glyphs) == 40, "ABI Font campos");
_Static_assert(sizeof(AudioStream) == 32, "ABI AudioStream");
_Static_assert(offsetof(AudioStream, sampleRate) == 16 && offsetof(AudioStream, sampleSize) == 20 && offsetof(AudioStream, channels) == 24, "ABI AudioStream campos");
_Static_assert(sizeof(RenderTexture) == 44, "ABI RenderTexture");
_Static_assert(offsetof(RenderTexture, texture) == 4 && offsetof(RenderTexture, depth) == 24, "ABI RenderTexture campos");
_Static_assert(sizeof(Color) == 4, "ABI Color");
_Static_assert(sizeof(Vector2) == 8 && sizeof(Vector3) == 12 && sizeof(Vector4) == 16, "ABI vectores");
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
// Instancia única de ventana y dispositivo de audio (raylib usa estado global)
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
        // La API segura garantiza que no quedan guards vivos al cerrar la
        // ventana; se limpian igualmente para no dejar estado obsoleto si el
        // shim se usa desde código crudo.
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
// Guards de contexto: impiden anidar frames, modos de dibujo y fuente GUI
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
// Cámara: operaciones por valor (evita raw<Camera3D> en los wrappers)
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
// raymath: funciones con parámetros de salida convertidas a valores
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
// Shaders: uniforms tipados sin exponer punteros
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
// Fuentes: codepoints UTF-8 sin exponer int*
// ---------------------------------------------------------------------------

// Decodifica un codepoint UTF-8 estricto. Devuelve -1 al final o si la
// secuencia es inválida (bytes de continuación, overlong, surrogados o
// codepoints fuera de U+10FFFF).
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
    if (count > 1000000) return empty; // límite defensivo de codepoints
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

// ---------------------------------------------------------------------------
// Audio: copia propia para música en memoria y validación de UpdateAudioStream
// ---------------------------------------------------------------------------

typedef struct RpMusicOwned {
    void *ctxData;
    unsigned char *data;
    struct RpMusicOwned *next;
} RpMusicOwned;

static RpMusicOwned *rp_music_owned = NULL;
static pthread_mutex_t rp_music_mutex = PTHREAD_MUTEX_INITIALIZER;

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
    pthread_mutex_lock(&rp_music_mutex);
    node->next = rp_music_owned;
    rp_music_owned = node;
    pthread_mutex_unlock(&rp_music_mutex);
    return music;
}

void rp_unload_music_stream(Music music) {
    RpMusicOwned *node = NULL;
    pthread_mutex_lock(&rp_music_mutex);
    RpMusicOwned **link = &rp_music_owned;
    while (*link != NULL) {
        if ((*link)->ctxData == music.ctxData) {
            node = *link;
            *link = node->next;
            break;
        }
        link = &(*link)->next;
    }
    pthread_mutex_unlock(&rp_music_mutex);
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
// raygui: buffers acotados, tooltip copiado y estilo validado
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
static pthread_mutex_t rp_tooltip_mutex = PTHREAD_MUTEX_INITIALIZER;

void rp_gui_set_tooltip(const char *text) {
    char *copy = NULL;
    if (text != NULL) {
        size_t len = strlen(text);
        copy = (char *)malloc(len + 1);
        if (copy != NULL) memcpy(copy, text, len + 1);
    }
    pthread_mutex_lock(&rp_tooltip_mutex);
    char *old = rp_tooltip_copy;
    rp_tooltip_copy = copy;
    GuiSetTooltip(rp_tooltip_copy);
    pthread_mutex_unlock(&rp_tooltip_mutex);
    free(old);
}

// Códigos de retorno de las cargas de estilo:
//   1 = cargado, 0 = argumento/búfer inválido o no soportado,
//   -1 = prohibido con with_font activo.
//
// raygui 5.1 no valida longitudes ni ids al parsear .rgs: los ids fuera de
// rango escriben fuera de guiStyle y los tamaños incoherentes leen fuera del
// búfer. El shim valida y aplica las propiedades directamente con GuiSetStyle,
// rechazando secciones de fuente personalizada (para eso está with_font).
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
    if (fontDataSize != 0) return 0; // fuente personalizada: usar with_font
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

// Parsea una línea de .rgs de texto. Devuelve 1 si es una propiedad válida,
// 0 si debe ignorarse y -1 si el archivo es inválido o usa una fuente.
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
    // 'f' carga fuentes desde el estilo; no se acepta en la capa segura.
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
