// Utilidades mínimas de la capa extendida. Mantienen los punteros dentro de C
// para que la API pública de PenguScript no exponga raw<T>.
#include <stdlib.h>
#include "raylib.h"

static int rp_next_codepoint(const unsigned char *texto, int len, int *pos) {
    int i = *pos;
    if (i >= len) return -1;
    unsigned char c = texto[i++];
    unsigned int cp;
    if (c < 0x80) {
        cp = c;
    } else if ((c & 0xE0) == 0xC0 && i < len) {
        cp = ((unsigned int)(c & 0x1F) << 6) | (texto[i++] & 0x3F);
    } else if ((c & 0xF0) == 0xE0 && i + 1 < len) {
        cp = ((unsigned int)(c & 0x0F) << 12) | ((unsigned int)(texto[i] & 0x3F) << 6) | (texto[i + 1] & 0x3F);
        i += 2;
    } else if ((c & 0xF8) == 0xF0 && i + 2 < len) {
        cp = ((unsigned int)(c & 0x07) << 18) | ((unsigned int)(texto[i] & 0x3F) << 12) | ((unsigned int)(texto[i + 1] & 0x3F) << 6) | (texto[i + 2] & 0x3F);
        i += 3;
    } else {
        cp = 0xFFFD;
    }
    *pos = i;
    return (int)cp;
}

Font rp_load_font_ex_utf8(const char *fileName, int fontSize, const char *utf8, int len) {
    int count = 0;
    int pos = 0;
    while (pos < len) {
        rp_next_codepoint((const unsigned char *)utf8, len, &pos);
        count++;
    }
    int *codepoints = (int *)malloc(sizeof(int) * (size_t)(count > 0 ? count : 1));
    if (codepoints == NULL) {
        return LoadFontEx(fileName, fontSize, NULL, 0);
    }
    int index = 0;
    pos = 0;
    while (pos < len) {
        int cp = rp_next_codepoint((const unsigned char *)utf8, len, &pos);
        if (cp >= 0) codepoints[index++] = cp;
    }
    Font font = LoadFontEx(fileName, fontSize, count > 0 ? codepoints : NULL, count);
    free(codepoints);
    return font;
}

void rp_update_audio_stream(AudioStream stream, const char *datos, int frames) {
    UpdateAudioStream(stream, (const void *)datos, frames);
}

#include "raygui.h"

int rp_gui_text_box(Rectangle bounds, char *text, int textSize, bool editMode) {
    return GuiTextBox(bounds, text, textSize, editMode);
}

int rp_gui_value_box_float(Rectangle bounds, const char *text, char *textValue, float *value, bool editMode) {
    return GuiValueBoxFloat(bounds, text, textValue, value, editMode);
}

int rp_gui_text_input_box(Rectangle bounds, const char *title, const char *message, char *text, int textSize, const char *btnText, int *btnActive, bool *secretViewActive) {
    return GuiTextInputBox(bounds, title, message, text, textSize, btnText, btnActive, secretViewActive);
}
