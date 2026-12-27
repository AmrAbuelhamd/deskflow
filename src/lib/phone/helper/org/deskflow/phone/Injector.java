/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

package org.deskflow.phone;

import android.content.Context;
import android.hardware.input.InputManager;
import android.os.SystemClock;
import android.view.InputDevice;
import android.view.InputEvent;
import android.view.KeyCharacterMap;
import android.view.KeyEvent;
import android.view.MotionEvent;

import java.lang.reflect.Method;

/** Input that Android takes from its shell, with no device behind it. */
final class Injector {
  private static final int ASYNC = 0;
  private static final int WAIT_FOR_FINISH = 2;

  private final InputManager manager;
  private final Method injectInputEvent;

  Injector(Context context) throws ReflectiveOperationException {
    manager = (InputManager) context.getSystemService(Context.INPUT_SERVICE);
    injectInputEvent = InputManager.class.getMethod("injectInputEvent", InputEvent.class, int.class);
  }

  void key(int action, int keyCode, int meta, int repeat, long downTime) throws ReflectiveOperationException {
    inject(keyEvent(action, keyCode, meta, repeat, downTime), ASYNC);
  }

  void click(int keyCode) throws ReflectiveOperationException {
    long now = SystemClock.uptimeMillis();
    key(KeyEvent.ACTION_DOWN, keyCode, 0, 0, now);
    key(KeyEvent.ACTION_UP, keyCode, 0, 0, now);
  }

  /** Returns once the app has dealt with it. */
  void clickAndWait(int keyCode) throws ReflectiveOperationException {
    long now = SystemClock.uptimeMillis();
    inject(keyEvent(KeyEvent.ACTION_DOWN, keyCode, 0, 0, now), WAIT_FOR_FINISH);
    inject(keyEvent(KeyEvent.ACTION_UP, keyCode, 0, 0, now), WAIT_FOR_FINISH);
  }

  /** The wheel's movement counts for ACTION_SCROLL only. */
  void mouse(int action, float x, float y, float right, float up) throws ReflectiveOperationException {
    MotionEvent.PointerCoords coords = new MotionEvent.PointerCoords();
    coords.x = x;
    coords.y = y;
    coords.setAxisValue(MotionEvent.AXIS_HSCROLL, right);
    coords.setAxisValue(MotionEvent.AXIS_VSCROLL, up);
    motion(action, coords, SystemClock.uptimeMillis(), MotionEvent.TOOL_TYPE_MOUSE, InputDevice.SOURCE_MOUSE);
  }

  void finger(int action, float x, float y, long downTime) throws ReflectiveOperationException {
    MotionEvent.PointerCoords coords = new MotionEvent.PointerCoords();
    coords.x = x;
    coords.y = y;
    coords.size = 1;
    coords.pressure = action == MotionEvent.ACTION_UP ? 0 : 1;
    motion(action, coords, downTime, MotionEvent.TOOL_TYPE_FINGER, InputDevice.SOURCE_TOUCHSCREEN);
  }

  private void motion(int action, MotionEvent.PointerCoords coords, long downTime, int tool, int source)
      throws ReflectiveOperationException {
    MotionEvent.PointerProperties pointer = new MotionEvent.PointerProperties();
    pointer.id = 0;
    pointer.toolType = tool;
    inject(
        MotionEvent.obtain(downTime, SystemClock.uptimeMillis(), action, 1,
            new MotionEvent.PointerProperties[] {pointer}, new MotionEvent.PointerCoords[] {coords}, 0, 0, 1, 1, 0, 0,
            source, 0),
        ASYNC);
  }

  private static KeyEvent keyEvent(int action, int keyCode, int meta, int repeat, long downTime) {
    return new KeyEvent(downTime, SystemClock.uptimeMillis(), action, keyCode, repeat, meta,
        KeyCharacterMap.VIRTUAL_KEYBOARD, 0, 0, InputDevice.SOURCE_KEYBOARD);
  }

  private void inject(InputEvent event, int mode) throws ReflectiveOperationException {
    if (!(boolean) injectInputEvent.invoke(manager, event, mode)) {
      System.err.println("Android refused " + event);
    }
  }
}
