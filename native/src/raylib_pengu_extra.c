// Utilidades de la capa extendida de raylib-penguscript.
//
// La API pública de PenguScript no expone raw<T> ni unsafe: este shim mantiene
// los punteros temporales, los búferes acotados y los guards globales de
// ventana/audio en C. Solo se usan desde los wrappers seguros.
#include <limits.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "raylib.h"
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
_Static_assert(sizeof(Vector2) == 8 && sizeof(Vector3) == 12, "ABI vectores");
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

int rp_gui_font_begin(Font font) {
    if (!atomic_load(&rp_frame_active)) return 0;
    if (!rp_begin_exclusive(&rp_gui_font_active)) return 0;
    GuiSetFont(font);
    return 1;
}

void rp_gui_font_end(void) {
    if (atomic_exchange(&rp_gui_font_active, false)) {
        GuiSetFont(GetFontDefault());
    }
}

// ---------------------------------------------------------------------------
// Fuentes: codepoints UTF-8 sin exponer int*
// ---------------------------------------------------------------------------

static int rp_next_codepoint(const unsigned char *text, size_t len, size_t *pos) {
    size_t i = *pos;
    if (i >= len) return -1;
    unsigned char c = text[i++];
    unsigned int cp;
    if (c < 0x80) {
        cp = c;
    } else if ((c & 0xE0) == 0xC0 && i < len) {
        cp = ((unsigned int)(c & 0x1F) << 6) | (text[i++] & 0x3F);
    } else if ((c & 0xF0) == 0xE0 && i + 1 < len) {
        cp = ((unsigned int)(c & 0x0F) << 12) | ((unsigned int)(text[i] & 0x3F) << 6) | (text[i + 1] & 0x3F);
        i += 2;
    } else if ((c & 0xF8) == 0xF0 && i + 2 < len) {
        cp = ((unsigned int)(c & 0x07) << 18) | ((unsigned int)(text[i] & 0x3F) << 12) | ((unsigned int)(text[i + 1] & 0x3F) << 6) | (text[i + 2] & 0x3F);
        i += 3;
    } else {
        cp = 0xFFFD;
    }
    *pos = i;
    return (int)cp;
}

Font rp_load_font_ex_utf8(const char *fileName, int fontSize, const char *utf8, size_t len) {
    Font empty = { 0 };
    if (fileName == NULL || utf8 == NULL || fontSize <= 0 || len > (size_t)INT_MAX) return empty;
    if (len > (size_t)INT_MAX / sizeof(int)) return empty;

    int count = 0;
    size_t pos = 0;
    while (pos < len) {
        rp_next_codepoint((const unsigned char *)utf8, len, &pos);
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
            int cp = rp_next_codepoint((const unsigned char *)utf8, len, &pos);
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
    if (!IsMusicValid(music)) {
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

int rp_gui_load_style(const char *path) {
    if (path == NULL || atomic_load(&rp_gui_font_active)) return 0;
    GuiLoadStyle(path);
    return 1;
}

int rp_gui_load_style_default(void) {
    if (atomic_load(&rp_gui_font_active)) return 0;
    GuiLoadStyleDefault();
    return 1;
}

int rp_gui_load_style_from_memory(const char *data, size_t len) {
    if (data == NULL || len < 12 || len > (size_t)INT_MAX) return 0;
    if (memcmp(data, "rGS ", 4) != 0) return 0;
    if (atomic_load(&rp_gui_font_active)) return 0;
    GuiLoadStyleFromMemory((const unsigned char *)data, (int)len);
    return 1;
}
