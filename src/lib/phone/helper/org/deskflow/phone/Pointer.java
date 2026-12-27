/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

package org.deskflow.phone;

import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PixelFormat;
import android.os.Build;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceControl;

/**
 * The pointer: a picture above everything else on the screen. Apps see a mouse while it moves around and a finger while
 * its button is held, as every app knows what to do with a finger.
 *
 * <p>Android has a pointer too, but no device can put it at a given place: Android speeds up the movements of a mouse,
 * and swaps the screen's width and height for a pen when the phone is turned.
 */
final class Pointer {
  // An arrow that points at 0, 0 and its white edge, in dp
  private static final float[] ARROW = {0, 0, 0, 16.5f, 3.8f, 13, 6.2f, 18.6f, 8.6f, 17.6f, 6.2f, 12.1f, 11.4f, 12.1f};
  private static final float EDGE = 1.2f;
  private static final int SIZE = 22;

  private final Screen screen;
  private final Injector injector;
  private final SurfaceControl picture;
  private final SurfaceControl.Transaction change = new SurfaceControl.Transaction();
  private final float edge;
  private float x; // as fractions of the screen
  private float y;
  private boolean shown;
  private long pressed; // since when, or 0

  Pointer(Screen screen, Injector injector) throws ReflectiveOperationException {
    this.screen = screen;
    this.injector = injector;
    float density = screen.density();
    edge = EDGE * density;
    int size = Math.round(SIZE * density);
    picture =
        new SurfaceControl.Builder()
            .setName("Deskflow pointer")
            .setBufferSize(size, size)
            .setFormat(PixelFormat.TRANSLUCENT)
            .build();
    Surface surface = new Surface(picture);
    Canvas canvas = surface.lockCanvas(null);
    canvas.translate(edge, edge);
    canvas.scale(density, density);
    draw(canvas);
    surface.unlockCanvasAndPost(canvas);

    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
      // or Android would keep taps from what's below it, as if it was there to mislead
      SurfaceControl.Transaction.class
          .getMethod("setTrustedOverlay", SurfaceControl.class, boolean.class)
          .invoke(change, picture, true);
    }
  }

  private static void draw(Canvas canvas) {
    Path arrow = new Path();
    arrow.moveTo(ARROW[0], ARROW[1]);
    for (int i = 2; i < ARROW.length; i += 2) {
      arrow.lineTo(ARROW[i], ARROW[i + 1]);
    }
    arrow.close();
    Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    paint.setColor(Color.WHITE);
    paint.setStyle(Paint.Style.STROKE);
    paint.setStrokeJoin(Paint.Join.ROUND);
    paint.setStrokeWidth(2 * EDGE);
    canvas.drawPath(arrow, paint);
    paint.setColor(Color.BLACK);
    paint.setStyle(Paint.Style.FILL);
    canvas.drawPath(arrow, paint);
  }

  /** Shows the pointer at a place given as fractions of the screen. */
  synchronized void moveTo(float toX, float toY) throws ReflectiveOperationException {
    x = toX;
    y = toY;
    shown = true;
    place();
    if (pressed != 0) {
      injector.finger(MotionEvent.ACTION_MOVE, xInPixels(), yInPixels(), pressed);
    } else {
      injector.mouse(MotionEvent.ACTION_HOVER_MOVE, xInPixels(), yInPixels(), 0, 0);
    }
  }

  synchronized void press(boolean down) throws ReflectiveOperationException {
    if (down && shown && pressed == 0) {
      pressed = SystemClock.uptimeMillis();
      injector.finger(MotionEvent.ACTION_DOWN, xInPixels(), yInPixels(), pressed);
    } else if (!down && pressed != 0) {
      injector.finger(MotionEvent.ACTION_UP, xInPixels(), yInPixels(), pressed);
      pressed = 0;
    }
  }

  synchronized void scroll(float right, float up) throws ReflectiveOperationException {
    injector.mouse(MotionEvent.ACTION_SCROLL, xInPixels(), yInPixels(), right, up);
  }

  synchronized void hide() throws ReflectiveOperationException {
    press(false);
    injector.mouse(MotionEvent.ACTION_HOVER_EXIT, xInPixels(), yInPixels(), 0, 0);
    shown = false;
    place();
  }

  /** Puts the picture where the pointer is, also when the screen has got another shape. */
  synchronized void place() {
    change
        .setPosition(picture, xInPixels() - edge, yInPixels() - edge)
        .setLayer(picture, Integer.MAX_VALUE)
        .setVisibility(picture, shown)
        .apply();
  }

  private float xInPixels() {
    return Math.round(x * (screen.widthInPixels() - 1));
  }

  private float yInPixels() {
    return Math.round(y * (screen.heightInPixels() - 1));
  }
}
