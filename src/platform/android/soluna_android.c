#include <android/log.h>
#include <android/input.h>
#include <android/keycodes.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <lauxlib.h>
#include "sokol/sokol_app.h"
#include "soluna_android.h"

static void *
log_output(void *arg) {
	FILE *input = arg;
	char line[4096];
	while (fgets(line, sizeof(line), input)) {
		__android_log_write(ANDROID_LOG_INFO, "Soluna", line);
	}
	fclose(input);
	return NULL;
}

static void
redirect_logs(void) {
	int fds[2];
	if (pipe(fds) != 0) {
		return;
	}
	FILE *input = fdopen(fds[0], "r");
	pthread_t thread;
	if (input && pthread_create(&thread, NULL, log_output, input) == 0) {
		pthread_detach(thread);
		dup2(fds[1], STDOUT_FILENO);
		dup2(fds[1], STDERR_FILENO);
		setvbuf(stdout, NULL, _IOLBF, 0);
		setvbuf(stderr, NULL, _IOLBF, 0);
	} else if (input) {
		fclose(input);
	} else {
		close(fds[0]);
	}
	close(fds[1]);
}

const char *
soluna_android_datadir(void) {
	const ANativeActivity *activity = sapp_android_get_native_activity();
	return activity->internalDataPath;
}

static void
app_path(lua_State *L, JNIEnv *env, jobject info, jclass cls, const char *field, const char *suffix) {
	jfieldID id = (*env)->GetFieldID(env, cls, field, "Ljava/lang/String;");
	jstring value = id ? (*env)->GetObjectField(env, info, id) : NULL;
	const char *path = value ? (*env)->GetStringUTFChars(env, value, NULL) : NULL;
	if (path == NULL) {
		(*env)->ExceptionClear(env);
		luaL_error(L, "Cannot read ApplicationInfo.%s", field);
	}
	lua_pushfstring(L, "%s%s", path, suffix);
	(*env)->ReleaseStringUTFChars(env, value, path);
}

// sokol_main runs on the NativeActivity thread.
void
soluna_android_args(lua_State *L) {
	redirect_logs();
	const ANativeActivity *activity = sapp_android_get_native_activity();
	if (chdir(activity->internalDataPath) != 0) {
		luaL_error(L, "Cannot enter the app data directory");
	}
	JNIEnv *env = activity->env;
	jclass cls = (*env)->GetObjectClass(env, activity->clazz);
	jmethodID method = cls ? (*env)->GetMethodID(env, cls, "getApplicationInfo",
		"()Landroid/content/pm/ApplicationInfo;") : NULL;
	jobject info = method ? (*env)->CallObjectMethod(env, activity->clazz, method) : NULL;
	jclass info_class = info ? (*env)->GetObjectClass(env, info) : NULL;
	if (info_class == NULL) {
		(*env)->ExceptionClear(env);
		luaL_error(L, "Cannot read ApplicationInfo");
	}
	app_path(L, env, info, info_class, "sourceDir", "");
	lua_setfield(L, -2, "zipfile");
	app_path(L, env, info, info_class, "nativeLibraryDir", "/lib?.so");
	lua_setfield(L, -2, "cpath");
}

struct activity_call {
	JNIEnv *env;
	const ANativeActivity *activity;
	jmethodID method;
	bool attached;
};

static bool
end_call(struct activity_call *call) {
	JNIEnv *env = call->env;
	bool success = !(*env)->ExceptionCheck(env);
	if (!success) {
		(*env)->ExceptionDescribe(env);
		(*env)->ExceptionClear(env);
	}
	(*env)->PopLocalFrame(env, NULL);
	if (call->attached) {
		JavaVM *vm = call->activity->vm;
		(*vm)->DetachCurrentThread(vm);
	}
	return success;
}

static bool
begin_call(struct activity_call *call, const char *method, const char *signature) {
	call->activity = sapp_android_get_native_activity();
	if (!call->activity) {
		return false;
	}
	JavaVM *vm = call->activity->vm;
	jint status = (*vm)->GetEnv(vm, (void **)&call->env, JNI_VERSION_1_6);
	call->attached = status == JNI_EDETACHED;
	if (call->attached) {
		status = (*vm)->AttachCurrentThread(vm, &call->env, NULL);
	}
	if (status != JNI_OK) {
		return false;
	}
	JNIEnv *env = call->env;
	if ((*env)->PushLocalFrame(env, 4) != JNI_OK) {
		(*env)->ExceptionClear(env);
		if (call->attached) {
			(*vm)->DetachCurrentThread(vm);
		}
		return false;
	}
	jclass klass = (*env)->GetObjectClass(env, call->activity->clazz);
	call->method = klass ? (*env)->GetMethodID(env, klass, method, signature) : NULL;
	if (!call->method) {
		end_call(call);
		return false;
	}
	return true;
}

static jbyteArray
new_bytes(JNIEnv *env, const void *src, size_t size) {
	if (size > INT_MAX) {
		return NULL;
	}
	jbyteArray bytes = (*env)->NewByteArray(env, (jsize)size);
	if (bytes && size) {
		(*env)->SetByteArrayRegion(env, bytes, 0, (jsize)size, src);
	}
	return bytes;
}

static bool
call_text(const char *method, const char *text, size_t size) {
	struct activity_call call;
	if (!begin_call(&call, method, "([B)V")) {
		return false;
	}
	JNIEnv *env = call.env;
	jbyteArray bytes = new_bytes(env, text, size);
	if (bytes) {
		(*env)->CallVoidMethod(env, call.activity->clazz, call.method, bytes);
	}
	return end_call(&call) && bytes != NULL;
}

bool
soluna_android_open_url(const char *url) {
	return call_text("openUrl", url, strlen(url));
}

void
soluna_android_set_title(const char *title) {
	call_text("setTaskTitle", title, strlen(title));
}

void
soluna_android_set_icon(const sapp_image_desc *image) {
	struct activity_call call;
	if (begin_call(&call, "setTaskIcon", "([BII)V")) {
		JNIEnv *env = call.env;
		jbyteArray bytes = new_bytes(env, image->pixels.ptr, image->pixels.size);
		if (bytes) {
			(*env)->CallVoidMethod(env, call.activity->clazz, call.method, bytes, image->width, image->height);
		}
		end_call(&call);
	}
}

void
soluna_android_set_mouse_cursor(int cursor) {
	struct activity_call call;
	if (begin_call(&call, "setMouseCursor", "(I)V")) {
		(*call.env)->CallVoidMethod(call.env, call.activity->clazz, call.method, cursor);
		end_call(&call);
	}
}

bool
soluna_android_set_clipboard(const char *text, size_t size) {
	return call_text("setClipboardText", text, size);
}

void
soluna_android_set_ime_rect(bool visible, bool focus, float x, float y, float w, float h, uint32_t color) {
	struct activity_call call;
	if (begin_call(&call, "setImeRect", "(ZZFFFFI)V")) {
		(*call.env)->CallVoidMethod(call.env, call.activity->clazz, call.method,
			(jboolean)visible, (jboolean)focus, x, y, w, h, (jint)color);
		end_call(&call);
	}
}

void
soluna_android_set_ime_font(const char *name, float size) {
	struct activity_call call;
	if (begin_call(&call, "setImeFont", "([BF)V")) {
		JNIEnv *env = call.env;
		jbyteArray bytes = name ? new_bytes(env, name, strlen(name)) : NULL;
		if (!name || bytes) {
			(*env)->CallVoidMethod(env, call.activity->clazz, call.method, bytes, size);
		}
		end_call(&call);
	}
}

static void
request_paste(void) {
	struct activity_call call;
	if (begin_call(&call, "pasteClipboard", "()V")) {
		(*call.env)->CallVoidMethod(call.env, call.activity->clazz, call.method);
		end_call(&call);
	}
}

static uint32_t
key_character(int device, int key, int meta) {
	struct activity_call call;
	if (!begin_call(&call, "keyCharacter", "(III)I")) {
		return 0;
	}
	jint code = (*call.env)->CallIntMethod(call.env, call.activity->clazz, call.method, device, key, meta);
	return end_call(&call) && code >= 32 && code != 127 ? (uint32_t)code : 0;
}

struct input_item {
	char *text;
	size_t size;
	sapp_keycode key;
	bool clipboard;
};

#define INPUT_CAPACITY 256
#define MAX_IME_TEXT_BYTES (256 * 1024)

// IME and clipboard callbacks run on Android's UI thread. Only the app thread dispatches events.
static pthread_mutex_t input_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct input_item input_queue[INPUT_CAPACITY];
static unsigned input_read, input_count;
static bool input_running;

static bool
queue_input(struct input_item item) {
	pthread_mutex_lock(&input_mutex);
	bool queued = input_running && input_count < INPUT_CAPACITY;
	if (queued) {
		input_queue[(input_read + input_count++) % INPUT_CAPACITY] = item;
	}
	pthread_mutex_unlock(&input_mutex);
	return queued;
}

static bool
take_input(struct input_item *item) {
	pthread_mutex_lock(&input_mutex);
	bool ready = input_count > 0;
	if (ready) {
		*item = input_queue[input_read];
		input_read = (input_read + 1) % INPUT_CAPACITY;
		--input_count;
	}
	pthread_mutex_unlock(&input_mutex);
	return ready;
}

void
soluna_android_start_input(void) {
	pthread_mutex_lock(&input_mutex);
	input_running = true;
	pthread_mutex_unlock(&input_mutex);
}

void
soluna_android_stop_input(void) {
	pthread_mutex_lock(&input_mutex);
	input_running = false;
	pthread_mutex_unlock(&input_mutex);
	struct input_item item;
	while (take_input(&item)) {
		free(item.text);
	}
}

static bool
queue_text(JNIEnv *env, jbyteArray text, size_t max_size, bool clipboard) {
	size_t size = (*env)->GetArrayLength(env, text);
	if (size > max_size) {
		return false;
	}
	char *bytes = malloc(size + 1);
	if (!bytes) {
		return false;
	}
	(*env)->GetByteArrayRegion(env, text, 0, (jsize)size, (jbyte *)bytes);
	bytes[size] = '\0';
	if (!(*env)->ExceptionCheck(env) && (!clipboard || !memchr(bytes, '\0', size)) &&
		queue_input((struct input_item){ .text = bytes, .size = size, .clipboard = clipboard })) {
		return true;
	}
	free(bytes);
	return false;
}

JNIEXPORT jboolean JNICALL
Java_org_soluna_SolunaActivity_queueText(JNIEnv *env, jclass klass, jbyteArray text) {
	return queue_text(env, text, MAX_IME_TEXT_BYTES, false);
}

JNIEXPORT jboolean JNICALL
Java_org_soluna_SolunaActivity_editKeys(JNIEnv *env, jclass klass, jint before, jint after) {
	if (before < 0 || after < 0 || before > INPUT_CAPACITY - after) {
		return false;
	}
	pthread_mutex_lock(&input_mutex);
	bool queued = input_running && before + after <= INPUT_CAPACITY - input_count;
	if (queued) {
		for (int i = 0; i < before + after; ++i) {
			sapp_keycode key = i < before ? SAPP_KEYCODE_BACKSPACE : SAPP_KEYCODE_DELETE;
			input_queue[(input_read + input_count++) % INPUT_CAPACITY] = (struct input_item){ .key = key };
		}
	}
	pthread_mutex_unlock(&input_mutex);
	return queued;
}

JNIEXPORT jboolean JNICALL
Java_org_soluna_SolunaActivity_receiveClipboard(JNIEnv *env, jclass klass, jbyteArray text) {
	sapp_desc desc = sapp_query_desc();
	return desc.enable_clipboard && queue_text(env, text, (size_t)desc.clipboard_size - 1, true);
}

static sapp_event
input_event(sapp_event_type type) {
	ANativeWindow *window = (ANativeWindow *)sapp_android_get_native_window();
	return (sapp_event){
		.type = type, .frame_count = sapp_frame_count(), .mouse_button = SAPP_MOUSEBUTTON_INVALID,
		.framebuffer_width = sapp_width(), .framebuffer_height = sapp_height(),
		.window_width = window ? ANativeWindow_getWidth(window) : 0,
		.window_height = window ? ANativeWindow_getHeight(window) : 0,
	};
}

void
soluna_android_poll_input(void (*emit)(const sapp_event *), void (*emit_text)(const char *, size_t)) {
	struct input_item item;
	for (unsigned i = 0; i < INPUT_CAPACITY && take_input(&item); ++i) {
		if (item.clipboard) {
			sapp_set_clipboard_string(item.text);
			sapp_event event = input_event(SAPP_EVENTTYPE_CLIPBOARD_PASTED);
			emit(&event);
		} else if (item.key) {
			sapp_event event = input_event(SAPP_EVENTTYPE_KEY_DOWN);
			event.key_code = item.key;
			emit(&event);
			event.type = SAPP_EVENTTYPE_KEY_UP;
			emit(&event);
		} else {
			// Keep each IME commit together across the app-to-Lua queue.
			emit_text(item.text, item.size);
		}
		free(item.text);
	}
}

static const sapp_keycode KEYCODES[] = {
	[AKEYCODE_SPACE] = SAPP_KEYCODE_SPACE,
	[AKEYCODE_APOSTROPHE] = SAPP_KEYCODE_APOSTROPHE,
	[AKEYCODE_COMMA] = SAPP_KEYCODE_COMMA,
	[AKEYCODE_MINUS] = SAPP_KEYCODE_MINUS,
	[AKEYCODE_PERIOD] = SAPP_KEYCODE_PERIOD,
	[AKEYCODE_SLASH] = SAPP_KEYCODE_SLASH,
	[AKEYCODE_SEMICOLON] = SAPP_KEYCODE_SEMICOLON,
	[AKEYCODE_EQUALS] = SAPP_KEYCODE_EQUAL,
	[AKEYCODE_LEFT_BRACKET] = SAPP_KEYCODE_LEFT_BRACKET,
	[AKEYCODE_BACKSLASH] = SAPP_KEYCODE_BACKSLASH,
	[AKEYCODE_RIGHT_BRACKET] = SAPP_KEYCODE_RIGHT_BRACKET,
	[AKEYCODE_GRAVE] = SAPP_KEYCODE_GRAVE_ACCENT,
	[AKEYCODE_ESCAPE] = SAPP_KEYCODE_ESCAPE,
	[AKEYCODE_ENTER] = SAPP_KEYCODE_ENTER,
	[AKEYCODE_TAB] = SAPP_KEYCODE_TAB,
	[AKEYCODE_DEL] = SAPP_KEYCODE_BACKSPACE,
	[AKEYCODE_INSERT] = SAPP_KEYCODE_INSERT,
	[AKEYCODE_FORWARD_DEL] = SAPP_KEYCODE_DELETE,
	[AKEYCODE_DPAD_RIGHT] = SAPP_KEYCODE_RIGHT,
	[AKEYCODE_DPAD_LEFT] = SAPP_KEYCODE_LEFT,
	[AKEYCODE_DPAD_DOWN] = SAPP_KEYCODE_DOWN,
	[AKEYCODE_DPAD_UP] = SAPP_KEYCODE_UP,
	[AKEYCODE_PAGE_UP] = SAPP_KEYCODE_PAGE_UP,
	[AKEYCODE_PAGE_DOWN] = SAPP_KEYCODE_PAGE_DOWN,
	[AKEYCODE_MOVE_HOME] = SAPP_KEYCODE_HOME,
	[AKEYCODE_MOVE_END] = SAPP_KEYCODE_END,
	[AKEYCODE_CAPS_LOCK] = SAPP_KEYCODE_CAPS_LOCK,
	[AKEYCODE_SCROLL_LOCK] = SAPP_KEYCODE_SCROLL_LOCK,
	[AKEYCODE_NUM_LOCK] = SAPP_KEYCODE_NUM_LOCK,
	[AKEYCODE_SYSRQ] = SAPP_KEYCODE_PRINT_SCREEN,
	[AKEYCODE_BREAK] = SAPP_KEYCODE_PAUSE,
	[AKEYCODE_NUMPAD_DOT] = SAPP_KEYCODE_KP_DECIMAL,
	[AKEYCODE_NUMPAD_DIVIDE] = SAPP_KEYCODE_KP_DIVIDE,
	[AKEYCODE_NUMPAD_MULTIPLY] = SAPP_KEYCODE_KP_MULTIPLY,
	[AKEYCODE_NUMPAD_SUBTRACT] = SAPP_KEYCODE_KP_SUBTRACT,
	[AKEYCODE_NUMPAD_ADD] = SAPP_KEYCODE_KP_ADD,
	[AKEYCODE_NUMPAD_ENTER] = SAPP_KEYCODE_KP_ENTER,
	[AKEYCODE_NUMPAD_EQUALS] = SAPP_KEYCODE_KP_EQUAL,
	[AKEYCODE_SHIFT_LEFT] = SAPP_KEYCODE_LEFT_SHIFT,
	[AKEYCODE_CTRL_LEFT] = SAPP_KEYCODE_LEFT_CONTROL,
	[AKEYCODE_ALT_LEFT] = SAPP_KEYCODE_LEFT_ALT,
	[AKEYCODE_META_LEFT] = SAPP_KEYCODE_LEFT_SUPER,
	[AKEYCODE_SHIFT_RIGHT] = SAPP_KEYCODE_RIGHT_SHIFT,
	[AKEYCODE_CTRL_RIGHT] = SAPP_KEYCODE_RIGHT_CONTROL,
	[AKEYCODE_ALT_RIGHT] = SAPP_KEYCODE_RIGHT_ALT,
	[AKEYCODE_META_RIGHT] = SAPP_KEYCODE_RIGHT_SUPER,
	[AKEYCODE_MENU] = SAPP_KEYCODE_MENU,
};

static sapp_keycode
map_key(int key) {
	if (key >= AKEYCODE_A && key <= AKEYCODE_Z) return SAPP_KEYCODE_A + key - AKEYCODE_A;
	if (key >= AKEYCODE_0 && key <= AKEYCODE_9) return SAPP_KEYCODE_0 + key - AKEYCODE_0;
	if (key >= AKEYCODE_F1 && key <= AKEYCODE_F12) return SAPP_KEYCODE_F1 + key - AKEYCODE_F1;
	if (key >= AKEYCODE_NUMPAD_0 && key <= AKEYCODE_NUMPAD_9) return SAPP_KEYCODE_KP_0 + key - AKEYCODE_NUMPAD_0;
	return (unsigned)key < sizeof(KEYCODES) / sizeof(KEYCODES[0]) ? KEYCODES[key] : SAPP_KEYCODE_INVALID;
}

static uint32_t
modifiers(int meta) {
	return (meta & AMETA_SHIFT_ON ? SAPP_MODIFIER_SHIFT : 0) |
		(meta & AMETA_CTRL_ON ? SAPP_MODIFIER_CTRL : 0) |
		(meta & AMETA_ALT_ON ? SAPP_MODIFIER_ALT : 0) |
		(meta & AMETA_META_ON ? SAPP_MODIFIER_SUPER : 0);
}

static bool
key_input(const AInputEvent *native, void (*emit)(const sapp_event *)) {
	int key = AKeyEvent_getKeyCode(native);
	int action = AKeyEvent_getAction(native);
	if (action != AKEY_EVENT_ACTION_DOWN && action != AKEY_EVENT_ACTION_UP) {
		return false;
	}
	bool down = action == AKEY_EVENT_ACTION_DOWN;
	int meta = AKeyEvent_getMetaState(native);
	sapp_event event = input_event(down ? SAPP_EVENTTYPE_KEY_DOWN : SAPP_EVENTTYPE_KEY_UP);
	event.key_code = map_key(key);
	event.key_repeat = AKeyEvent_getRepeatCount(native) > 0;
	event.modifiers = modifiers(meta);
	if (event.key_code) {
		emit(&event);
	}
	if (down && ((key == AKEYCODE_V && (meta & AMETA_CTRL_ON)) || key == AKEYCODE_PASTE)) {
		if (!event.key_repeat && sapp_query_desc().enable_clipboard) {
			request_paste();
		}
		return true;
	}
	// Leave Android Back, volume, and similar system keys to the activity.
	if (down && key != AKEYCODE_BACK && !(meta & (AMETA_CTRL_ON | AMETA_META_ON))) {
		event.char_code = key_character(AInputEvent_getDeviceId(native), key, meta);
		if (event.char_code) {
			event.type = SAPP_EVENTTYPE_CHAR;
			emit(&event);
			return true;
		}
	}
	return event.key_code != SAPP_KEYCODE_INVALID;
}

static bool
mouse_input(const AInputEvent *native, void (*emit)(const sapp_event *)) {
	static const int buttons[] = { AMOTION_EVENT_BUTTON_PRIMARY, AMOTION_EVENT_BUTTON_SECONDARY, AMOTION_EVENT_BUTTON_TERTIARY };
	static const sapp_mousebutton codes[] = { SAPP_MOUSEBUTTON_LEFT, SAPP_MOUSEBUTTON_RIGHT, SAPP_MOUSEBUTTON_MIDDLE };
	static int previous_buttons;
	static float previous_x, previous_y;
	int action = AMotionEvent_getAction(native) & AMOTION_EVENT_ACTION_MASK;
	int pressed = action == AMOTION_EVENT_ACTION_CANCEL ? 0 : AMotionEvent_getButtonState(native);
	if (action == AMOTION_EVENT_ACTION_DOWN && pressed == 0) {
		pressed = AMOTION_EVENT_BUTTON_PRIMARY;
	}
	sapp_event event = input_event(SAPP_EVENTTYPE_MOUSE_MOVE);
	if (event.window_width <= 0 || event.window_height <= 0) {
		return false;
	}
	// Match the framebuffer coordinates of sokol touch events.
	event.mouse_x = AMotionEvent_getX(native, 0) / event.window_width * event.framebuffer_width;
	event.mouse_y = AMotionEvent_getY(native, 0) / event.window_height * event.framebuffer_height;
	event.mouse_dx = event.mouse_x - previous_x;
	event.mouse_dy = event.mouse_y - previous_y;
	event.modifiers = modifiers(AMotionEvent_getMetaState(native));
	if (pressed & buttons[0]) event.modifiers |= SAPP_MODIFIER_LMB;
	if (pressed & buttons[1]) event.modifiers |= SAPP_MODIFIER_RMB;
	if (pressed & buttons[2]) event.modifiers |= SAPP_MODIFIER_MMB;
	if (action == AMOTION_EVENT_ACTION_HOVER_ENTER) {
		event.type = SAPP_EVENTTYPE_MOUSE_ENTER;
		emit(&event);
	}
	if (event.mouse_dx != 0 || event.mouse_dy != 0) {
		event.type = SAPP_EVENTTYPE_MOUSE_MOVE;
		emit(&event);
		previous_x = event.mouse_x;
		previous_y = event.mouse_y;
	}
	for (unsigned i = 0; i < sizeof(buttons) / sizeof(buttons[0]); ++i) {
		if ((pressed ^ previous_buttons) & buttons[i]) {
			event.type = pressed & buttons[i] ? SAPP_EVENTTYPE_MOUSE_DOWN : SAPP_EVENTTYPE_MOUSE_UP;
			event.mouse_button = codes[i];
			emit(&event);
		}
	}
	previous_buttons = pressed;
	if (action == AMOTION_EVENT_ACTION_SCROLL) {
		event.type = SAPP_EVENTTYPE_MOUSE_SCROLL;
		event.scroll_x = AMotionEvent_getAxisValue(native, AMOTION_EVENT_AXIS_HSCROLL, 0);
		event.scroll_y = AMotionEvent_getAxisValue(native, AMOTION_EVENT_AXIS_VSCROLL, 0);
		emit(&event);
	} else if (action == AMOTION_EVENT_ACTION_HOVER_EXIT) {
		event.type = SAPP_EVENTTYPE_MOUSE_LEAVE;
		emit(&event);
	}
	return true;
}

bool
soluna_android_input(const void *event, void (*emit)(const sapp_event *), void (*emit_text)(const char *, size_t)) {
	// Deliver earlier IME commits before this key, mouse or touch event.
	soluna_android_poll_input(emit, emit_text);
	if (soluna_android_gamepad_event(event)) {
		return true;
	}
	if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_KEY) {
		return key_input(event, emit);
	}
	if (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_MOTION &&
		(AInputEvent_getSource(event) & AINPUT_SOURCE_MOUSE) == AINPUT_SOURCE_MOUSE) {
		return mouse_input(event, emit);
	}
	return false;
}
