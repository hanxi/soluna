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
import android.view.Gravity;
import android.view.InputDevice;
import android.view.KeyCharacterMap;
import android.view.MotionEvent;
import android.view.PointerIcon;
import android.view.View;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;
import android.widget.FrameLayout;
import android.widget.PopupWindow;

import java.nio.charset.StandardCharsets;

public final class SolunaActivity extends NativeActivity {
	static {
		System.loadLibrary("soluna_android");
	}

	private static native void gamepadConnection(int deviceId, boolean connected, int ltAxis, int rtAxis);
	private static native boolean queueText(byte[] text);
	private static native boolean editKeys(int before, int after);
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
		@Override public void onInputDeviceRemoved(int id) { gamepadConnection(id, false, -1, -1); }
	};

	private static int triggerAxis(InputDevice device, int axis, int alternate) {
		if (device.getMotionRange(axis) != null) return axis;
		return device.getMotionRange(alternate) != null ? alternate : -1;
	}

	private void updateGamepad(int id) {
		InputDevice device = inputManager.getInputDevice(id);
		if (device != null && !device.isVirtual() &&
			(device.supportsSource(InputDevice.SOURCE_GAMEPAD) || device.supportsSource(InputDevice.SOURCE_JOYSTICK))) {
			gamepadConnection(id, true,
				triggerAxis(device, MotionEvent.AXIS_LTRIGGER, MotionEvent.AXIS_BRAKE),
				triggerAxis(device, MotionEvent.AXIS_RTRIGGER, MotionEvent.AXIS_GAS));
		} else {
			gamepadConnection(id, false, -1, -1);
		}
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
			gamepadConnection(id, false, -1, -1);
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
			if (editor != null) editor.committed = "";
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
		runOnUiThread(() -> { if (editor != null) editor.committed = ""; });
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
			if (focus || !visible) editor.committed = "";
			if (!visible) {
				if (editor.getVisibility() == View.VISIBLE) {
					editor.clearPreedit();
					ime.hideSoftInputFromWindow(editor.getWindowToken(), 0);
					editor.setVisibility(View.GONE);
				}
				return;
			}
			float density = getResources().getDisplayMetrics().density;
			FrameLayout.LayoutParams layout = (FrameLayout.LayoutParams)editor.getLayoutParams();
			layout.leftMargin = Math.max(0, Math.round(x * density));
			layout.topMargin = Math.max(0, Math.round(y * density));
			layout.width = Math.max(Math.round(width * density), getWindow().getDecorView().getWidth() - layout.leftMargin);
			layout.height = Math.max(Math.round(height * density), (int)Math.ceil(editor.paint.getFontSpacing()));
			editor.setLayoutParams(layout);
			editor.paint.setColor(color == 0 ? Color.WHITE : color);
			editor.preedit.invalidate();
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
			editor.paint.setTextSize(size > 0 ? size * getResources().getDisplayMetrics().density : editor.defaultSize);
			editor.preedit.invalidate();
		});
	}

	private final class Editor extends View {
		final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
		final float defaultSize = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, 16, getResources().getDisplayMetrics());
		// Android may create another connection while the IME still uses the previous one.
		private BaseInputConnection composing;
		// NativeActivity renders directly to the window surface. Draw preedit in a separate window.
		private final View preedit = new View(SolunaActivity.this) {
			@Override protected void onDraw(Canvas canvas) {
				if (composing == null) return;
				Editable text = composing.getEditable();
				canvas.drawText(text, 0, text.length(), 0, -paint.ascent(), paint);
			}
		};
		private final PopupWindow popup = new PopupWindow(preedit, 0, 0, false);
		private final int[] position = new int[2];
		// Only the recent IME commits before the cursor are known to this view.
		private String committed = "";

		private void remember(String text) {
			String tail = committed + text;
			int start = Math.max(0, tail.length() - 256);
			if (start > 0 && Character.isLowSurrogate(tail.charAt(start))) ++start;
			committed = tail.substring(start);
		}

		private boolean deleteCommitted(int before, int after, boolean codePoints) {
			if (before < 0 || after < 0) return false;
			int end = committed.length();
			int start;
			if (codePoints) {
				start = committed.offsetByCodePoints(end, -Math.min(before, committed.codePointCount(0, end)));
			} else {
				// A single key still works outside the known text. Do not guess longer ranges.
				if (after > 1 || (before > end && before > 1)) return false;
				start = Math.max(0, end - before);
				if (start < end && Character.isLowSurrogate(committed.charAt(start))) return false;
				if (before <= end) before = committed.codePointCount(start, end);
			}
			if (!editKeys(before, after)) return false;
			committed = committed.substring(0, start);
			return true;
		}

		Editor() {
			super(SolunaActivity.this);
			setFocusableInTouchMode(true);
			paint.setTextSize(defaultSize);
			popup.setTouchable(false);
		}

		@Override public boolean onCheckIsTextEditor() { return true; }

		private void clearPreedit() {
			if (composing != null) {
				Editable text = composing.getEditable();
				text.clear();
				BaseInputConnection.removeComposingSpans(text);
				composing = null;
			}
			popup.dismiss();
		}

		private void updatePreedit() {
			if (composing == null || composing.getEditable().length() == 0 || !isShown() || !hasWindowFocus()) {
				popup.dismiss();
				return;
			}
			getLocationInWindow(position);
			if (popup.isShowing()) {
				popup.update(position[0], position[1], getWidth(), getHeight());
			} else {
				popup.setWidth(getWidth());
				popup.setHeight(getHeight());
				popup.showAtLocation(this, Gravity.TOP | Gravity.LEFT, position[0], position[1]);
			}
			preedit.invalidate();
		}

		@Override protected void onLayout(boolean changed, int left, int top, int right, int bottom) {
			if (changed) updatePreedit();
		}

		@Override public void onWindowFocusChanged(boolean focused) {
			super.onWindowFocusChanged(focused);
			updatePreedit();
		}

		@Override protected void onDetachedFromWindow() {
			clearPreedit();
			super.onDetachedFromWindow();
		}

		@Override public InputConnection onCreateInputConnection(EditorInfo attributes) {
			attributes.inputType = InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_MULTI_LINE;
			attributes.imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_FLAG_NO_ENTER_ACTION;
			attributes.initialSelStart = attributes.initialSelEnd = 0;
			return new BaseInputConnection(this, true) {
				@Override public boolean setComposingText(CharSequence text, int cursor) {
					if (composing != null && composing != this) clearPreedit();
					if (!super.setComposingText(text, cursor)) return false;
					composing = this;
					updatePreedit();
					return true;
				}

				@Override public boolean commitText(CharSequence text, int cursor) {
					String value = text.toString();
					if (!queueText(value.getBytes(StandardCharsets.UTF_8))) {
						Log.w("Soluna", "Could not queue committed IME text");
						return false;
					}
					remember(value);
					clearPreedit();
					return true;
				}

				@Override public boolean finishComposingText() {
					if (composing == this && getEditable().length() != 0 && isShown()) {
						return commitText(getEditable().toString(), 1);
					}
					return super.finishComposingText();
				}

				private boolean deleteText(int before, int after, boolean codePoints) {
					if (composing == this && getEditable().length() != 0) {
						boolean result = codePoints ? super.deleteSurroundingTextInCodePoints(before, after) :
							super.deleteSurroundingText(before, after);
						updatePreedit();
						return result;
					}
					return deleteCommitted(before, after, codePoints);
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
		}
	}
}
