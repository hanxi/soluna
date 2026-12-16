#ifndef SOLUNA_ANDROID_H
#define SOLUNA_ANDROID_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <lua.h>

struct sapp_event;
struct sapp_image_desc;

void soluna_android_args(lua_State *L);
const char *soluna_android_datadir(void);
bool soluna_android_open_url(const char *url);
void soluna_android_set_title(const char *title);
void soluna_android_set_icon(const struct sapp_image_desc *image);
void soluna_android_set_mouse_cursor(int cursor);
bool soluna_android_input(const void *event, void (*emit)(const struct sapp_event *), void (*emit_text)(const char *, size_t));
bool soluna_android_gamepad_event(const void *event);
void soluna_android_gamepad_reset(void);
void soluna_android_start_input(void);
void soluna_android_stop_input(void);
void soluna_android_poll_input(void (*emit)(const struct sapp_event *), void (*emit_text)(const char *, size_t));
bool soluna_android_set_clipboard(const char *text, size_t size);
void soluna_android_set_ime_rect(bool visible, bool focus, float x, float y, float w, float h, uint32_t color);
void soluna_android_set_ime_font(const char *name, float size);

#endif
