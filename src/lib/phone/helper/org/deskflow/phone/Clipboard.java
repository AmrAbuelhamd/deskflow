/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

package org.deskflow.phone;

import android.content.ClipData;
import android.content.ClipDescription;
import android.content.ClipboardManager;
import android.content.Context;
import android.os.Handler;
import android.os.PersistableBundle;
import android.os.SystemClock;
import android.view.KeyEvent;

import java.lang.reflect.Constructor;

/** Copied text. */
final class Clipboard implements ClipboardManager.OnPrimaryClipChangedListener {
  interface Listener {
    void onCopied(String text);
  }

  // Android 13 shows a preview of whatever is copied, unless the shell asks it not to
  private static final String NO_PREVIEW = "com.android.systemui.SUPPRESS_CLIPBOARD_OVERLAY";

  // Some apps only look at what was copied a moment after they've dealt with the key, 20 ms or so
  private static final int PASTE_MS = 200;

  private final ClipboardManager manager;
  private final Listener listener;
  private String last;

  Clipboard(Context context, Handler handler, Listener listener) throws ReflectiveOperationException {
    // getSystemService() would make one for the system's package, which the shell may not use
    Constructor<ClipboardManager> constructor =
        ClipboardManager.class.getDeclaredConstructor(Context.class, Handler.class);
    constructor.setAccessible(true);
    manager = constructor.newInstance(context, handler);
    this.listener = listener;
    last = text(manager.getPrimaryClip());
    manager.addPrimaryClipChangedListener(this);
  }

  synchronized void set(String text) {
    last = text;
    manager.setPrimaryClip(clip(text));
  }

  @Override
  public void onPrimaryClipChanged() {
    String text;
    synchronized (this) {
      text = text(manager.getPrimaryClip());
      if (text == null || text.equals(last)) {
        return;
      }
      last = text;
    }
    listener.onCopied(text);
  }

  /** Types what no keyboard has: pastes it, and puts back what was copied before. */
  synchronized void paste(String text, Injector injector) throws ReflectiveOperationException {
    ClipData before = manager.getPrimaryClip();
    String lastBefore = last;
    last = text; // so that it isn't taken for something that was copied
    manager.setPrimaryClip(clip(text));
    injector.clickAndWait(KeyEvent.KEYCODE_PASTE);
    SystemClock.sleep(PASTE_MS);
    try {
      if (before != null) {
        before.getDescription().setExtras(noPreview());
        manager.setPrimaryClip(before);
      } else {
        manager.clearPrimaryClip();
      }
    } catch (SecurityException e) {
      // a picture, for example, that only its own app may put there
      manager.clearPrimaryClip();
    }
    last = lastBefore;
  }

  private static String text(ClipData clip) {
    CharSequence text = clip == null || clip.getItemCount() == 0 ? null : clip.getItemAt(0).getText();
    return text == null ? null : text.toString();
  }

  private static ClipData clip(String text) {
    ClipData clip = ClipData.newPlainText("Deskflow", text);
    clip.getDescription().setExtras(noPreview());
    return clip;
  }

  private static PersistableBundle noPreview() {
    PersistableBundle extras = new PersistableBundle();
    extras.putBoolean(NO_PREVIEW, true);
    return extras;
  }
}
