package org.soluna;

import org.soluna.SolunaActivity.Edit;

public final class InputTest {
	public static void main(String[] args) {
		// Word completion and repeated finishComposingText must not replay the prefix.
		Edit edit = new Edit("hell", 4, "hello");
		assert edit.insert.equals("o") && edit.before == 0 && edit.after == 0;
		edit = new Edit("hello", 5, "hello");
		assert edit.insert.isEmpty() && edit.end == 5 && edit.before == 0 && edit.after == 0;

		// A selection-only edit starts the movement at the previous caret.
		edit = new Edit("hello", 3, "hello");
		assert edit.end == 3 && edit.insert.isEmpty();
		edit = new Edit("你好世界", 2, "你好中国世界");
		assert edit.insert.equals("中国") && edit.end == 4;
		edit = new Edit("hllo", 1, "hello");
		assert edit.insert.equals("e") && edit.end == 2;
		edit = new Edit("aaa", 1, "aaaa");
		assert edit.insert.equals("a") && edit.end == 2;

		// Replacement across the caret counts an emoji as one Lua character.
		edit = new Edit("a😀bc", 3, "a😃c");
		assert edit.before == 1 && edit.after == 1 && edit.insert.equals("😃");
		edit = new Edit("a😀bc", 3, "abc");
		assert edit.before == 1 && edit.after == 0 && edit.insert.isEmpty();

		// The spaces around a fresh context must never be committed to Lua.
		edit = new Edit("  ", 1, " wo ");
		assert edit.before == 0 && edit.after == 0 && edit.insert.equals("wo");
		edit = new Edit(" wo ", 3, " work ");
		assert edit.end == 5 && edit.insert.equals("rk");
		edit = new Edit("  ", 1, "   ");
		assert edit.insert.equals(" ") && edit.end == 2;
		edit = new Edit(" 😀 ", 3, "  ");
		assert edit.before == 1 && edit.after == 0 && edit.insert.isEmpty();

		// The popup never needs to open a gap between committed characters.
		SolunaActivity.PreeditLayout box = new SolunaActivity.PreeditLayout();
		box.place(80, 400, 24, 6, 100, 36, 540);
		assert box.left == 80 && box.top == 358;
		box.place(510, 10, 24, 6, 100, 36, 540);
		assert box.left == 440 && box.top == 40;
		box.place(510, 400, 24, 6, 540, 36, 540);
		assert box.left == 0 && box.top == 358;
	}
}
