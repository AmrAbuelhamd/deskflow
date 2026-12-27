/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

package org.deskflow.phone;

import android.system.ErrnoException;
import android.system.Os;
import android.system.OsConstants;

import java.io.FileDescriptor;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;

/** An input device made from a HID descriptor. Android sees it as plugged in until this process ends. */
final class Uhid {
  static final int VENDOR = 0x4446;

  private static final int CREATE2 = 11;
  private static final int INPUT2 = 12;
  private static final int BUS_USB = 3;

  private final FileDescriptor device;

  Uhid(String name, int product, int[] descriptor) throws IOException {
    // struct uhid_create2_req
    ByteBuffer request = ByteBuffer.allocate(4 + 128 + 64 + 64 + 2 + 2 + 4 * 4 + descriptor.length);
    request.order(ByteOrder.nativeOrder());
    request.putInt(CREATE2);
    request.put(name.getBytes(StandardCharsets.UTF_8));
    request.position(4 + 128 + 64 + 64);
    request.putShort((short) descriptor.length);
    request.putShort((short) BUS_USB);
    request.putInt(VENDOR);
    request.putInt(product);
    request.putInt(0); // version
    request.putInt(0); // country
    for (int item : descriptor) {
      request.put((byte) item);
    }

    try {
      device = Os.open("/dev/uhid", OsConstants.O_RDWR | OsConstants.O_CLOEXEC, 0);
    } catch (ErrnoException e) {
      throw new IOException("this phone doesn't let its shell add input devices", e);
    }
    write(request);
  }

  void send(byte... report) throws IOException {
    // struct uhid_input2_req
    ByteBuffer request = ByteBuffer.allocate(4 + 2 + report.length);
    request.order(ByteOrder.nativeOrder());
    request.putInt(INPUT2);
    request.putShort((short) report.length);
    request.put(report);
    write(request);
  }

  private void write(ByteBuffer request) throws IOException {
    try {
      Os.write(device, request.array(), 0, request.capacity());
    } catch (ErrnoException e) {
      throw new IOException("couldn't write to /dev/uhid", e);
    }
  }
}
