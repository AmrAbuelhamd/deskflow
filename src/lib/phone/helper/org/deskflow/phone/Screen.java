/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

package org.deskflow.phone;

import android.content.Context;
import android.hardware.display.DisplayManager;
import android.os.Handler;
import android.os.PowerManager;
import android.util.DisplayMetrics;
import android.view.Display;

/** The phone's screen. */
final class Screen implements DisplayManager.DisplayListener {
  interface Listener {
    void onScreenSize(int width, int height);
  }

  private final DisplayManager displays;
  private final PowerManager power;
  private Listener listener;
  private DisplayMetrics metrics;

  Screen(Context context) {
    displays = (DisplayManager) context.getSystemService(Context.DISPLAY_SERVICE);
    power = (PowerManager) context.getSystemService(Context.POWER_SERVICE);
    update();
  }

  /** Tells the size now, and again whenever the phone is turned. */
  void follow(Handler handler, Listener listener) {
    this.listener = listener;
    displays.registerDisplayListener(this, handler);
    update();
    report();
  }

  boolean isOn() {
    return power.isInteractive();
  }

  synchronized int widthInPixels() {
    return metrics.widthPixels;
  }

  synchronized int heightInPixels() {
    return metrics.heightPixels;
  }

  synchronized float density() {
    return metrics.density;
  }

  @Override
  public void onDisplayChanged(int id) {
    if (id == Display.DEFAULT_DISPLAY && update()) {
      report();
    }
  }

  @Override
  public void onDisplayAdded(int id) {}

  @Override
  public void onDisplayRemoved(int id) {}

  @SuppressWarnings("deprecation") // what replaces getRealMetrics() needs a window
  private synchronized boolean update() {
    DisplayMetrics now = new DisplayMetrics();
    displays.getDisplay(Display.DEFAULT_DISPLAY).getRealMetrics(now);
    boolean changed = !now.equals(metrics);
    metrics = now;
    return changed;
  }

  private void report() {
    // in dp, which are about as big as a computer's points, so the pointer keeps its speed
    listener.onScreenSize(Math.round(widthInPixels() / density()), Math.round(heightInPixels() / density()));
  }
}
