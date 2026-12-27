/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

package org.deskflow.phone;

import android.os.Handler;
import android.os.Looper;
import android.view.KeyEvent;

import java.io.BufferedInputStream;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.EOFException;
import java.io.File;
import java.io.FileDescriptor;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;

/**
 * Makes the phone a screen of the computer it's plugged into. Deskflow copies this to the phone, runs it there with adb
 * and talks to it through that one connection. Nothing of it is left on the phone once that ends.
 *
 * <p>PhoneMessages.h has the other end of the messages.
 */
public final class Main implements Screen.Listener, Clipboard.Listener {
  // from the computer
  private static final int MOVE = 1;
  private static final int LEAVE = 2;
  private static final int BUTTON = 3;
  private static final int WHEEL = 4;
  private static final int KEY_DOWN = 5;
  private static final int KEY_REPEAT = 6;
  private static final int KEY_UP = 7;
  private static final int SET_CLIPBOARD = 8;

  // to the computer
  private static final int SCREEN_SIZE = 1;
  private static final int COPIED = 2;

  private static final int LEFT = 1;
  private static final int MIDDLE = 2;
  private static final int RIGHT = 3;
  private static final int BACK = 4;
  private static final int FORWARD = 5;

  private static final float WHEEL_CLICK = 120;

  private final OutputStream out;
  private final Injector injector;
  private final Screen screen;
  private final Pointer pointer;
  private final Clipboard clipboard;
  private final Keys keys;

  private Main(OutputStream out) throws ReflectiveOperationException, IOException {
    this.out = out;
    ShellContext context = ShellContext.create();
    Handler handler = new Handler(Looper.getMainLooper());
    injector = new Injector(context);
    screen = new Screen(context);
    pointer = new Pointer(screen, injector);
    clipboard = new Clipboard(context, handler, this);
    keys = new Keys(context, injector, clipboard);
    screen.follow(handler, this); // last, as the computer starts once it knows the size
  }

  @SuppressWarnings("deprecation") // prepareMainLooper() is for whoever starts a process, as this does
  public static void main(String... args) {
    // only messages may go out, and what Android's own code prints would end up between them
    OutputStream out = new FileOutputStream(FileDescriptor.out);
    System.setOut(System.err);
    new File(System.getProperty("java.class.path")).delete(); // it's loaded, so leave nothing behind

    int status = 0;
    try {
      Looper.prepareMainLooper();
      Main main = new Main(out);
      Thread reader = new Thread(() -> main.follow(new FileInputStream(FileDescriptor.in)));
      reader.start();
      Looper.loop();
    } catch (ReflectiveOperationException | IOException | RuntimeException e) {
      e.printStackTrace();
      status = 1;
    }
    Runtime.getRuntime().halt(status);
  }

  /** Does what the computer says until it hangs up. */
  private void follow(FileInputStream stream) {
    DataInputStream in = new DataInputStream(new BufferedInputStream(stream));
    try {
      while (true) {
        int type = in.readUnsignedByte();
        byte[] content = new byte[in.readInt()];
        in.readFully(content);
        try {
          handle(type, new DataInputStream(new ByteArrayInputStream(content)), content);
        } catch (ReflectiveOperationException | RuntimeException e) {
          e.printStackTrace(); // this one didn't work, the next may
        }
      }
    } catch (EOFException e) {
      Runtime.getRuntime().halt(0);
    } catch (IOException e) {
      e.printStackTrace();
      Runtime.getRuntime().halt(1);
    }
  }

  private void handle(int type, DataInputStream message, byte[] content)
      throws ReflectiveOperationException, IOException {
    switch (type) {
      case MOVE:
        wakeUp();
        float x = message.readUnsignedShort() / 65535f;
        pointer.moveTo(x, message.readUnsignedShort() / 65535f);
        break;
      case LEAVE:
        keys.releaseAll();
        pointer.hide();
        break;
      case BUTTON:
        button(message.readUnsignedByte(), message.readBoolean());
        break;
      case WHEEL:
        float right = message.readInt() / WHEEL_CLICK;
        float up = message.readInt() / WHEEL_CLICK;
        if (!wakeUp()) {
          pointer.scroll(right, up);
        }
        break;
      case KEY_DOWN:
        int key = message.readUnsignedShort();
        int keyCode = message.readInt();
        int letter = message.readInt();
        int meta = message.readInt();
        String language = new String(content, 14, content.length - 14, StandardCharsets.UTF_8);
        if (!wakeUp()) {
          keys.press(key, keyCode, letter, meta, language);
        }
        break;
      case KEY_REPEAT:
        keys.repeat(message.readUnsignedShort(), message.readUnsignedShort());
        break;
      case KEY_UP:
        keys.release(message.readUnsignedShort());
        break;
      case SET_CLIPBOARD:
        clipboard.set(new String(content, StandardCharsets.UTF_8));
        break;
      default:
        System.err.println("unknown message " + type);
        break;
    }
  }

  /** Turns the screen on if it's off. The click or key that does so does nothing else, as nobody could see what. */
  private boolean wakeUp() throws ReflectiveOperationException {
    if (screen.isOn()) {
      return false;
    }
    injector.click(KeyEvent.KEYCODE_WAKEUP);
    return true;
  }

  // A phone has no use for a right click, but no button for going back either
  private void button(int button, boolean down) throws ReflectiveOperationException {
    if (down && wakeUp()) {
      return;
    }
    if (button == LEFT) {
      pointer.press(down);
    } else if (down && (button == RIGHT || button == BACK)) {
      injector.click(KeyEvent.KEYCODE_BACK);
    } else if (down && button == MIDDLE) {
      injector.click(KeyEvent.KEYCODE_HOME);
    } else if (down && button == FORWARD) {
      injector.click(KeyEvent.KEYCODE_FORWARD);
    }
  }

  @Override
  public void onScreenSize(int width, int height) {
    pointer.place();
    send(SCREEN_SIZE, message -> {
      message.writeInt(width);
      message.writeInt(height);
    });
  }

  @Override
  public void onCopied(String text) {
    send(COPIED, message -> message.write(text.getBytes(StandardCharsets.UTF_8)));
  }

  private interface Content {
    void writeTo(DataOutputStream message) throws IOException;
  }

  private synchronized void send(int type, Content content) {
    try {
      ByteArrayOutputStream bytes = new ByteArrayOutputStream();
      content.writeTo(new DataOutputStream(bytes));
      ByteArrayOutputStream message = new ByteArrayOutputStream();
      DataOutputStream header = new DataOutputStream(message);
      header.writeByte(type);
      header.writeInt(bytes.size());
      bytes.writeTo(message);
      message.writeTo(out);
      out.flush();
    } catch (IOException e) {
      Runtime.getRuntime().halt(1); // nobody's listening any more
    }
  }
}
