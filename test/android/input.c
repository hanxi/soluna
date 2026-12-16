#include <assert.h>
#include "platform/android/soluna_android.c"

// Supply the NDK events and window state that normally come from the device.
struct AInputEvent {
	int type, action, key;
};

int32_t AInputEvent_getType(const AInputEvent *e) { return e->type; }
int32_t AInputEvent_getSource(const AInputEvent *e) { return AINPUT_SOURCE_KEYBOARD; }
int32_t AInputEvent_getDeviceId(const AInputEvent *e) { return 1; }
int32_t AKeyEvent_getAction(const AInputEvent *e) { return e->action; }
int32_t AKeyEvent_getKeyCode(const AInputEvent *e) { return e->key; }
int32_t AKeyEvent_getMetaState(const AInputEvent *e) { return 0; }
int32_t AKeyEvent_getRepeatCount(const AInputEvent *e) { return 0; }
const void *sapp_android_get_native_activity(void) { return NULL; }
const void *sapp_android_get_native_window(void) { return NULL; }
uint64_t sapp_frame_count(void) { return 1; }
int sapp_width(void) { return 720; }
int sapp_height(void) { return 1600; }
sapp_desc sapp_query_desc(void) { return (sapp_desc){0}; }
void sapp_set_clipboard_string(const char *s) { assert(0); }

static int count;

static void
text(const char *s, size_t size) {
	assert(size == strlen("中") && strcmp(s, "中") == 0);
	++count;
}

static void
key(const sapp_event *ev) {
	assert(ev->key_code == SAPP_KEYCODE_BACKSPACE);
	if (ev->type == SAPP_EVENTTYPE_KEY_DOWN) {
		assert(count == 1);
		--count;
	}
}

int
main(void) {
	soluna_android_start_input();
	// One frame: an IME commit followed by a physical Backspace.
	assert(queue_input((struct input_item){ .text = strdup("中"), .size = strlen("中") }));
	AInputEvent backspace = { AINPUT_EVENT_TYPE_KEY, AKEY_EVENT_ACTION_DOWN, AKEYCODE_DEL };
	assert(soluna_android_input(&backspace, key, text));
	soluna_android_poll_input(key, text);
	assert(count == 0);

	// A keyboard can also send a deletion through InputConnection.
	assert(queue_input((struct input_item){ .text = strdup("中"), .size = strlen("中") }));
	assert(Java_org_soluna_SolunaActivity_editKeys(NULL, NULL, 1, 0));
	soluna_android_poll_input(key, text);
	assert(count == 0);
	soluna_android_stop_input();
	return 0;
}
