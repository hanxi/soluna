package org.soluna;

import android.app.ActivityManager;
import android.app.NativeActivity;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.hardware.input.InputManager;
import android.net.Uri;
import android.os.Bundle;
import android.text.Editable;
import android.text.InputType;
import android.util.Log;
import android.util.TypedValue;
import android.view.InputDevice;
import android.view.KeyCharacterMap;
import android.view.PointerIcon;
import android.view.View;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;
import android.widget.FrameLayout;

import java.nio.charset.StandardCharsets;

public final class SolunaActivity extends NativeActivity {
	static {
		System.loadLibrary("soluna_android");
	}

	private static native void gamepadConnection(int deviceId, boolean connected);
	private static native boolean queueText(byte[] text);
	private static native boolean editKey(boolean forward);
	private static native boolean receiveClipboard(byte[] text);
	private Editor editor;
	private String taskTitle;
	private Bitmap taskIcon;
	// Hardware key translation is called from the native app thread.
	private int deadKey;
	private InputManager inputManager;
	private final InputManager.InputDeviceListener gamepads = new InputManager.InputDeviceListener() {
		@Override public void onInputDeviceAdded(int id) { updateGamepad(id); }
		@Override public void onInputDeviceChanged(int id) { updateGamepad(id); }
		@Override public void onInputDeviceRemoved(int id) { gamepadConnection(id, false); }
	};

	private void updateGamepad(int id) {
		InputDevice device = inputManager.getInputDevice(id);
		gamepadConnection(id, device != null && !device.isVirtual() &&
			(device.supportsSource(InputDevice.SOURCE_GAMEPAD) || device.supportsSource(InputDevice.SOURCE_JOYSTICK)));
	}

	@Override protected void onCreate(Bundle savedInstanceState) {
		super.onCreate(savedInstanceState);
		editor = new Editor();
		editor.setVisibility(View.GONE);
		addContentView(editor, new FrameLayout.LayoutParams(1, 1));
		inputManager = getSystemService(InputManager.class);
		inputManager.registerInputDeviceListener(gamepads, null);
		for (int id : inputManager.getInputDeviceIds()) {
			updateGamepad(id);
		}
	}

	@Override protected void onDestroy() {
		inputManager.unregisterInputDeviceListener(gamepads);
		for (int id : inputManager.getInputDeviceIds()) {
			gamepadConnection(id, false);
		}
		super.onDestroy();
	}

	public void openUrl(byte[] url) {
		runOnUiThread(() -> {
			try {
				startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(new String(url, StandardCharsets.UTF_8))));
			} catch (ActivityNotFoundException | android.os.FileUriExposedException | SecurityException e) {
				Log.w("Soluna", "Could not open URL: " + e.getClass().getSimpleName());
			}
		});
	}

	@SuppressWarnings("deprecation")
	private void updateTaskDescription() {
		setTaskDescription(new ActivityManager.TaskDescription(taskTitle, taskIcon, 0));
	}

	public void setTaskTitle(byte[] title) {
		runOnUiThread(() -> {
			taskTitle = new String(title, StandardCharsets.UTF_8);
			setTitle(taskTitle);
			updateTaskDescription();
		});
	}

	public void setTaskIcon(byte[] rgba, int width, int height) {
		runOnUiThread(() -> {
			int[] pixels = new int[width * height];
			for (int i = 0, p = 0; i < pixels.length; ++i, p += 4) {
				pixels[i] = Color.argb(rgba[p + 3] & 255, rgba[p] & 255, rgba[p + 1] & 255, rgba[p + 2] & 255);
			}
			taskIcon = Bitmap.createBitmap(pixels, width, height, Bitmap.Config.ARGB_8888);
			updateTaskDescription();
		});
	}

	private static final int[] POINTER_ICONS = {
		PointerIcon.TYPE_ARROW, PointerIcon.TYPE_TEXT, PointerIcon.TYPE_CROSSHAIR,
		PointerIcon.TYPE_HAND, PointerIcon.TYPE_HORIZONTAL_DOUBLE_ARROW, PointerIcon.TYPE_VERTICAL_DOUBLE_ARROW,
		PointerIcon.TYPE_TOP_LEFT_DIAGONAL_DOUBLE_ARROW, PointerIcon.TYPE_TOP_RIGHT_DIAGONAL_DOUBLE_ARROW,
		PointerIcon.TYPE_ALL_SCROLL, PointerIcon.TYPE_NO_DROP,
	};

	public void setMouseCursor(int cursor) {
		runOnUiThread(() -> getWindow().getDecorView().setPointerIcon(
			cursor == 0 ? null : PointerIcon.getSystemIcon(this, POINTER_ICONS[cursor - 1])));
	}

	public void setClipboardText(byte[] bytes) {
		runOnUiThread(() -> getSystemService(ClipboardManager.class).setPrimaryClip(
			ClipData.newPlainText("Soluna", new String(bytes, StandardCharsets.UTF_8))));
	}

	public void pasteClipboard() {
		runOnUiThread(() -> {
			ClipData clip = getSystemService(ClipboardManager.class).getPrimaryClip();
			if (clip != null && clip.getItemCount() != 0) {
				CharSequence text = clip.getItemAt(0).getText();
				if (text != null && !receiveClipboard(text.toString().getBytes(StandardCharsets.UTF_8))) {
					Log.w("Soluna", "Could not deliver clipboard text");
				}
			}
		});
	}

	public int keyCharacter(int device, int key, int meta) {
		int character;
		try {
			character = KeyCharacterMap.load(device).get(key, meta);
		} catch (KeyCharacterMap.UnavailableException e) {
			return 0;
		}
		if ((character & KeyCharacterMap.COMBINING_ACCENT) != 0) {
			deadKey = character & KeyCharacterMap.COMBINING_ACCENT_MASK;
			return 0;
		}
		if (character != 0 && deadKey != 0) {
			int composed = KeyCharacterMap.getDeadChar(deadKey, character);
			if (composed == 0) {
				// The accent still belongs to the text when it cannot combine with this key.
				String text = new String(new int[] { deadKey, character }, 0, 2);
				if (queueText(text.getBytes(StandardCharsets.UTF_8))) {
					character = 0;
				}
			} else {
				character = composed;
			}
			deadKey = 0;
		}
		return character;
	}

	public void setImeRect(boolean visible, boolean focus, float x, float y, float width, float height, int color) {
		runOnUiThread(() -> {
			if (editor == null || isFinishing()) {
				return;
			}
			InputMethodManager ime = getSystemService(InputMethodManager.class);
			if (!visible) {
				if (editor.getVisibility() == View.VISIBLE) {
					ime.hideSoftInputFromWindow(editor.getWindowToken(), 0);
					editor.setVisibility(View.GONE);
				}
				return;
			}
			FrameLayout.LayoutParams layout = (FrameLayout.LayoutParams)editor.getLayoutParams();
			layout.leftMargin = Math.max(0, Math.round(x));
			layout.topMargin = Math.max(0, Math.round(y));
			layout.width = Math.max(Math.round(width), getWindow().getDecorView().getWidth() - layout.leftMargin);
			layout.height = Math.max(Math.round(height), (int)Math.ceil(editor.paint.getFontSpacing()));
			editor.setLayoutParams(layout);
			editor.paint.setColor(color == 0 ? Color.WHITE : color);
			editor.invalidate();
			if (focus || editor.getVisibility() != View.VISIBLE) {
				editor.setVisibility(View.VISIBLE);
				editor.requestFocus();
				editor.post(() -> {
					if (editor.hasFocus() && editor.isShown()) {
						ime.showSoftInput(editor, InputMethodManager.SHOW_IMPLICIT);
					}
				});
			}
		});
	}

	public void setImeFont(byte[] family, float size) {
		runOnUiThread(() -> {
			if (editor == null) {
				return;
			}
			editor.paint.setTypeface(family == null ? Typeface.DEFAULT :
				Typeface.create(new String(family, StandardCharsets.UTF_8), Typeface.NORMAL));
			editor.paint.setTextSize(size > 0 ? size : editor.defaultSize);
			editor.invalidate();
		});
	}

	private final class Editor extends View {
		final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
		final float defaultSize = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, 16, getResources().getDisplayMetrics());
		private BaseInputConnection connection;

		Editor() {
			super(SolunaActivity.this);
			setFocusableInTouchMode(true);
			paint.setTextSize(defaultSize);
		}

		@Override public boolean onCheckIsTextEditor() { return true; }

		@Override protected void onDraw(Canvas canvas) {
			if (connection != null) {
				Editable preedit = connection.getEditable();
				canvas.drawText(preedit, 0, preedit.length(), 0, -paint.ascent(), paint);
			}
		}

		@Override public InputConnection onCreateInputConnection(EditorInfo attributes) {
			attributes.inputType = InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_MULTI_LINE;
			attributes.imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_FLAG_NO_ENTER_ACTION;
			attributes.initialSelStart = attributes.initialSelEnd = 0;
			connection = new BaseInputConnection(this, true) {
				@Override public boolean setComposingText(CharSequence text, int cursor) {
					boolean result = super.setComposingText(text, cursor);
					invalidate();
					return result;
				}

				@Override public boolean commitText(CharSequence text, int cursor) {
					if (!queueText(text.toString().getBytes(StandardCharsets.UTF_8))) {
						Log.w("Soluna", "Could not queue committed IME text");
						return false;
					}
					getEditable().clear();
					removeComposingSpans(getEditable());
					invalidate();
					return true;
				}

				@Override public boolean finishComposingText() {
					if (getEditable().length() != 0 && isShown()) {
						return commitText(getEditable().toString(), 1);
					}
					return super.finishComposingText();
				}

				private boolean deleteText(int before, int after, boolean codePoints) {
					if (getEditable().length() != 0) {
						boolean result = codePoints ? super.deleteSurroundingTextInCodePoints(before, after) :
							super.deleteSurroundingText(before, after);
						invalidate();
						return result;
					}
					for (int i = 0; i < before; ++i) {
						if (!editKey(false)) return false;
					}
					for (int i = 0; i < after; ++i) {
						if (!editKey(true)) return false;
					}
					return true;
				}

				@Override public boolean deleteSurroundingText(int before, int after) {
					return deleteText(before, after, false);
				}

				@Override public boolean deleteSurroundingTextInCodePoints(int before, int after) {
					return deleteText(before, after, true);
				}

				@Override public boolean performContextMenuAction(int id) {
					if (id == android.R.id.paste) {
						pasteClipboard();
						return true;
					}
					return super.performContextMenuAction(id);
				}
			};
			return connection;
		}
	}
}
