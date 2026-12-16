#include <assert.h>
#include "platform/android/soluna_android.c"
#include "gamepad.c"

// Supply the NDK events and window state that normally come from the device.
struct AInputEvent {
	int type, action, key;
	float lt, rt;
};

int32_t AInputEvent_getType(const AInputEvent *e) { return e->type; }
int32_t
AInputEvent_getSource(const AInputEvent *e) {
	if (e->type == AINPUT_EVENT_TYPE_MOTION)
		return AINPUT_SOURCE_JOYSTICK;
	return e->key == AKEYCODE_DEL ? AINPUT_SOURCE_KEYBOARD : AINPUT_SOURCE_GAMEPAD;
}

float
AMotionEvent_getAxisValue(const AInputEvent *e, int32_t axis, size_t index) {
	if (axis == AMOTION_EVENT_AXIS_LTRIGGER)
		return e->lt;
	if (axis == AMOTION_EVENT_AXIS_GAS)
		return e->rt;
	return 0;
}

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

static void
triggers(void) {
	AInputEvent left = { AINPUT_EVENT_TYPE_KEY, AKEY_EVENT_ACTION_DOWN, AKEYCODE_BUTTON_L2 };
	AInputEvent right = { AINPUT_EVENT_TYPE_KEY, AKEY_EVENT_ACTION_DOWN, AKEYCODE_BUTTON_R2 };
	AInputEvent axes = { .type = AINPUT_EVENT_TYPE_MOTION, .action = AMOTION_EVENT_ACTION_MOVE, .lt = 0.5f, .rt = 0.7f };
	struct gamepad_state state;

	// Unregistered joystick motion must not fall through to sokol's touch handler.
	assert(soluna_android_input(&axes, key, text));
	assert(!soluna_android_gamepad_event(&left));
	assert(gamepad_getstate(0, &state));

	// Controller reporting keys and axes, in either order.
	Java_org_soluna_SolunaActivity_gamepadConnection(NULL, NULL, 1, true,
		AMOTION_EVENT_AXIS_LTRIGGER, AMOTION_EVENT_AXIS_GAS);
	assert(soluna_android_gamepad_event(&left));
	assert(soluna_android_gamepad_event(&axes));
	assert(soluna_android_gamepad_event(&right));
	assert(!gamepad_getstate(0, &state));
	assert(state.lt == 127 && state.rt == 178);
	soluna_android_gamepad_reset();
	assert(soluna_android_gamepad_event(&axes));
	assert(!gamepad_getstate(0, &state));
	assert(state.lt == 127 && state.rt == 178);
	assert(soluna_android_gamepad_event(&left));
	axes.lt = axes.rt = 0;
	assert(soluna_android_gamepad_event(&axes));
	assert(!gamepad_getstate(0, &state));
	assert(state.lt == 0 && state.rt == 0);

	// Digital-only triggers must survive a stick motion event.
	Java_org_soluna_SolunaActivity_gamepadConnection(NULL, NULL, 1, false, -1, -1);
	assert(gamepad_getstate(0, &state));
	assert(soluna_android_input(&axes, key, text));
	Java_org_soluna_SolunaActivity_gamepadConnection(NULL, NULL, 1, true, -1, -1);
	assert(soluna_android_gamepad_event(&left));
	assert(soluna_android_gamepad_event(&right));
	assert(soluna_android_gamepad_event(&axes));
	assert(!gamepad_getstate(0, &state));
	assert(state.lt == 255 && state.rt == 255);
	left.action = right.action = AKEY_EVENT_ACTION_UP;
	assert(soluna_android_gamepad_event(&left));
	assert(soluna_android_gamepad_event(&right));
	assert(!gamepad_getstate(0, &state));
	assert(state.lt == 0 && state.rt == 0);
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
	triggers();
	return 0;
}
