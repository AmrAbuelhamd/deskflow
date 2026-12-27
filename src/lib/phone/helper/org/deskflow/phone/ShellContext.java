/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

package org.deskflow.phone;

import android.content.AttributionSource;
import android.content.Context;
import android.content.ContextWrapper;
import android.os.Build;
import android.os.Process;

/** What Android's managers need to work outside an app: a context that says it's the shell, as this process is. */
final class ShellContext extends ContextWrapper {
  private static final String SHELL = "com.android.shell";

  private ShellContext(Context system) {
    super(system);
  }

  static ShellContext create() throws ReflectiveOperationException {
    Class<?> activityThread = Class.forName("android.app.ActivityThread");
    Object thread = activityThread.getMethod("systemMain").invoke(null);
    return new ShellContext((Context) activityThread.getMethod("getSystemContext").invoke(thread));
  }

  @Override
  public String getPackageName() {
    return SHELL;
  }

  @Override
  public String getOpPackageName() {
    return SHELL;
  }

  @Override
  public String getAttributionTag() {
    return null;
  }

  @Override
  public AttributionSource getAttributionSource() {
    if (Build.VERSION.SDK_INT < Build.VERSION_CODES.S) {
      return null;
    }
    return new AttributionSource.Builder(Process.myUid()).setPackageName(SHELL).build();
  }

  @Override
  public Context getApplicationContext() {
    return this;
  }
}
