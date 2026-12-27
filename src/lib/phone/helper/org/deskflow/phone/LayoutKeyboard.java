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
import android.view.KeyEvent;

import java.io.IOException;
import java.lang.reflect.Constructor;

/** A keyboard with one of Android's layouts, for letters that injected keys can't type. */
final class LayoutKeyboard {
  private static final int FIRST_PRODUCT = 0x0100;
  private static final int WAIT_MS = 2000;
  private static final int SETTLE_MS = 200;

  // One bit per key: the modifiers, then usages 0x04 to 0x64 without MISSING_USAGE
  private static final int[] DESCRIPTOR = {
    0x05, 0x01, 0x09, 0x06, 0xa1, 0x01, 0x05, 0x07, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, // a keyboard
    0x19, 0xe0, 0x29, 0xe7, 0x95, 0x08, 0x81, 0x02, // modifiers
    0x19, 0x04, 0x29, Layouts.MISSING_USAGE - 1, 0x95, Layouts.MISSING_USAGE - 0x04, 0x81, 0x02,
    0x19, Layouts.MISSING_USAGE + 1, 0x29, 0x64, 0x95, 0x64 - Layouts.MISSING_USAGE, 0x81, 0x02,
    0xc0,
  };
  private static final byte LEFT_SHIFT = 0x02;
  private static final byte RIGHT_ALT = 0x40;

  private final int product;
  private final Uhid device;

  LayoutKeyboard(Context context, String layout, int index) throws ReflectiveOperationException, IOException {
    InputManager manager = (InputManager) context.getSystemService(Context.INPUT_SERVICE);
    product = FIRST_PRODUCT + index;

    // before it's plugged in, so that Android opens it with this layout
    Class<?> identifierClass = Class.forName("android.hardware.input.InputDeviceIdentifier");
    Constructor<?> constructor = identifierClass.getConstructor(String.class, int.class, int.class);
    InputManager.class
        .getMethod("setCurrentKeyboardLayoutForInputDevice", identifierClass, String.class)
        .invoke(manager, constructor.newInstance("", Uhid.VENDOR, product), layout);

    device = new Uhid("Deskflow keyboard", product, DESCRIPTOR);
    for (long end = SystemClock.uptimeMillis() + WAIT_MS; find() == null; SystemClock.sleep(10)) {
      if (SystemClock.uptimeMillis() > end) {
        throw new IOException("Android didn't take the keyboard");
      }
    }
    SystemClock.sleep(SETTLE_MS); // until the app in front has heard of it too
  }

  /** Whether the key types this letter. Since Android 14, the phone picks the layout of a keyboard itself. */
  boolean types(Layouts.Key key, int letter) {
    InputDevice found = find();
    int meta = (key.shift ? KeyEvent.META_SHIFT_ON : 0) | (key.altGr ? KeyEvent.META_ALT_RIGHT_ON : 0);
    return found != null && found.getKeyCharacterMap().get(key.keyCode, meta) == letter;
  }

  void press(Layouts.Key key) throws IOException {
    byte[] report = new byte[1 + (0x64 - 0x04) / 8];
    report[0] = (byte) ((key.shift ? LEFT_SHIFT : 0) | (key.altGr ? RIGHT_ALT : 0));
    if (report[0] != 0) {
      device.send(report);
    }
    int bit = key.usage - (key.usage > Layouts.MISSING_USAGE ? 0x05 : 0x04);
    report[1 + bit / 8] = (byte) (1 << (bit % 8));
    device.send(report);
  }

  void release() throws IOException {
    device.send(new byte[1 + (0x64 - 0x04) / 8]);
  }

  private InputDevice find() {
    for (int id : InputDevice.getDeviceIds()) {
      InputDevice found = InputDevice.getDevice(id);
      if (found != null && found.getVendorId() == Uhid.VENDOR && found.getProductId() == product) {
        return found;
      }
    }
    return null;
  }
}
