/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

package org.deskflow.phone;

import android.content.Context;
import android.os.SystemClock;
import android.util.SparseArray;
import android.view.KeyCharacterMap;
import android.view.KeyEvent;

import java.io.IOException;
import java.util.HashMap;
import java.util.Map;

/** Types on the phone. */
final class Keys {
  private static final int SHIFT = KeyEvent.META_SHIFT_ON | KeyEvent.META_SHIFT_LEFT_ON;
  private static final int SHORTCUT = KeyEvent.META_CTRL_ON | KeyEvent.META_ALT_ON | KeyEvent.META_META_ON;

  // what's held while another key is pressed: its bits in that key's event, and its own key
  private static final int[][] MODIFIERS = {
    {SHIFT, KeyEvent.KEYCODE_SHIFT_LEFT},
    {KeyEvent.META_CTRL_ON | KeyEvent.META_CTRL_LEFT_ON, KeyEvent.KEYCODE_CTRL_LEFT},
    {KeyEvent.META_ALT_ON | KeyEvent.META_ALT_LEFT_ON, KeyEvent.KEYCODE_ALT_LEFT},
    {KeyEvent.META_META_ON | KeyEvent.META_META_LEFT_ON, KeyEvent.KEYCODE_META_LEFT},
  };

  // A keyboard's keys take a moment to get through Android, and another one's or injected ones could overtake them
  private static final int OVERTAKE_MS = 30;

  /** A key that's held down. */
  private static final class Held {
    final long downTime = SystemClock.uptimeMillis();
    int keyCode;
    int meta;
    int repeats;
    LayoutKeyboard keyboard; // null: an injected key
  }

  private final Context context;
  private final Injector injector;
  private final Clipboard clipboard;
  private final Layouts layouts;
  private final Map<Integer, Integer> plain = new HashMap<>(); // letter to key code, shifted ones negative
  private final Map<String, LayoutKeyboard> keyboards = new HashMap<>();
  private final SparseArray<Held> held = new SparseArray<>();
  private int modifiers; // the bits of those that are held now
  private LayoutKeyboard last; // the keyboard that was last typed on
  private long lastTyped; // and when

  Keys(Context context, Injector injector, Clipboard clipboard) {
    this.context = context;
    this.injector = injector;
    this.clipboard = clipboard;
    layouts = new Layouts(context);

    KeyCharacterMap map = KeyCharacterMap.load(KeyCharacterMap.VIRTUAL_KEYBOARD);
    for (int keyCode = KeyEvent.KEYCODE_0; keyCode <= KeyEvent.KEYCODE_PLUS; keyCode++) {
      plain.putIfAbsent(map.get(keyCode, 0), keyCode);
      plain.putIfAbsent(map.get(keyCode, SHIFT), -keyCode);
    }
    plain.remove(0);
  }

  /**
   * Presses a key: an Android key code, or 0 for the key that types the letter. The button tells the keys apart until
   * they're released.
   */
  void press(int button, int keyCode, int letter, int meta, String language)
      throws ReflectiveOperationException, IOException {
    release(button);

    Held key = new Held();
    key.keyCode = keyCode;
    key.meta = meta;
    boolean shortcut = (meta & SHORTCUT) != 0;
    if (keyCode == 0 && plain.containsKey(letter)) {
      int found = plain.get(letter);
      key.keyCode = Math.abs(found);
      if (!shortcut) {
        key.meta = found < 0 ? SHIFT : 0; // the computer's keyboard may need another Shift for it
      }
    } else if (keyCode == 0) {
      Layouts.Key found = layouts.find(letter, language);
      if (found != null && shortcut) {
        key.keyCode = found.keyCode;
      } else if (found == null || !type(found, letter, key)) {
        waitForOthers(null);
        hold(0);
        clipboard.paste(new String(Character.toChars(letter)), injector);
        return;
      }
    }
    if (key.keyboard == null) {
      waitForOthers(null);
      hold(key.meta);
      injector.key(KeyEvent.ACTION_DOWN, key.keyCode, key.meta, 0, key.downTime);
    }
    held.put(button, key);
  }

  void repeat(int button, int count) throws ReflectiveOperationException {
    Held key = held.get(button);
    if (key == null || key.keyboard != null) {
      return; // Android repeats the keys of a keyboard itself
    }
    for (int i = 0; i < count; i++) {
      injector.key(KeyEvent.ACTION_DOWN, key.keyCode, key.meta, ++key.repeats, key.downTime);
    }
  }

  void release(int button) throws ReflectiveOperationException, IOException {
    Held key = held.get(button);
    if (key == null) {
      return;
    }
    held.remove(button);
    if (key.keyboard != null) {
      key.keyboard.release();
      lastTyped = SystemClock.uptimeMillis();
    } else {
      injector.key(KeyEvent.ACTION_UP, key.keyCode, key.meta, 0, key.downTime);
    }
    if (held.size() == 0) {
      hold(0);
    }
  }

  void releaseAll() throws ReflectiveOperationException, IOException {
    while (held.size() > 0) {
      release(held.keyAt(0));
    }
  }

  /** Holds just these modifiers: apps go by their keys too, e.g. to select text with the arrows. */
  private void hold(int meta) throws ReflectiveOperationException {
    for (int[] modifier : MODIFIERS) {
      boolean wanted = (meta & modifier[0]) != 0;
      if (wanted != ((modifiers & modifier[0]) != 0)) {
        modifiers = wanted ? modifiers | modifier[0] : modifiers & ~modifier[0];
        injector.key(
            wanted ? KeyEvent.ACTION_DOWN : KeyEvent.ACTION_UP, modifier[1], modifiers, 0, SystemClock.uptimeMillis());
      }
    }
  }

  /** Lets keys get through that were typed on another keyboard than the next one, which is null for an injected key. */
  private void waitForOthers(LayoutKeyboard next) {
    long wait = lastTyped + OVERTAKE_MS - SystemClock.uptimeMillis();
    if (next != last && wait > 0) {
      SystemClock.sleep(wait);
    }
  }

  private boolean type(Layouts.Key found, int letter, Held key) {
    try {
      hold(0);
      LayoutKeyboard keyboard = keyboards.get(found.layout);
      if (keyboard == null) {
        keyboard = new LayoutKeyboard(context, found.layout, keyboards.size());
        keyboards.put(found.layout, keyboard);
      }
      if (!keyboard.types(found, letter)) {
        return false;
      }
      waitForOthers(keyboard);
      keyboard.press(found);
      last = keyboard;
      lastTyped = SystemClock.uptimeMillis();
      key.keyboard = keyboard;
      return true;
    } catch (ReflectiveOperationException | IOException e) {
      System.err.println("couldn't type on a keyboard with another layout: " + e);
      return false;
    }
  }
}
