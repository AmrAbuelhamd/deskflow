/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

package org.deskflow.phone;

import android.content.Context;
import android.content.res.Resources;
import android.hardware.input.InputManager;
import android.os.LocaleList;
import android.view.KeyEvent;

import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.lang.reflect.Method;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/** Finds the letters that Android's keyboard layouts have, such as the Russian ones. */
final class Layouts {
  /** How to type a letter: a key of a keyboard that has the given layout. */
  static final class Key {
    final String layout;
    final int usage; // the key, as a HID usage
    final int keyCode;
    final boolean shift;
    final boolean altGr;

    Key(String layout, int usage, int keyCode, boolean shift, boolean altGr) {
      this.layout = layout;
      this.usage = usage;
      this.keyCode = keyCode;
      this.shift = shift;
      this.altGr = altGr;
    }
  }

  // Android calls a keyboard with a Q a full one and tells every app that one was plugged in, which makes many start
  // their screen over. A keyboard without it goes unnoticed, so the letter on that key has to come from another layout.
  static final int MISSING_USAGE = 0x14;

  // usage, Linux key code and Android name of the keys that type something
  private static final Object[][] KEYS = {
    {0x04, 30, "A"}, {0x05, 48, "B"}, {0x06, 46, "C"}, {0x07, 32, "D"}, {0x08, 18, "E"}, {0x09, 33, "F"},
    {0x0a, 34, "G"}, {0x0b, 35, "H"}, {0x0c, 23, "I"}, {0x0d, 36, "J"}, {0x0e, 37, "K"}, {0x0f, 38, "L"},
    {0x10, 50, "M"}, {0x11, 49, "N"}, {0x12, 24, "O"}, {0x13, 25, "P"}, {0x14, 16, "Q"}, {0x15, 19, "R"},
    {0x16, 31, "S"}, {0x17, 20, "T"}, {0x18, 22, "U"}, {0x19, 47, "V"}, {0x1a, 17, "W"}, {0x1b, 45, "X"},
    {0x1c, 21, "Y"}, {0x1d, 44, "Z"}, {0x1e, 2, "1"}, {0x1f, 3, "2"}, {0x20, 4, "3"}, {0x21, 5, "4"},
    {0x22, 6, "5"}, {0x23, 7, "6"}, {0x24, 8, "7"}, {0x25, 9, "8"}, {0x26, 10, "9"}, {0x27, 11, "0"},
    {0x2c, 57, "SPACE"}, {0x2d, 12, "MINUS"}, {0x2e, 13, "EQUALS"}, {0x2f, 26, "LEFT_BRACKET"},
    {0x30, 27, "RIGHT_BRACKET"}, {0x31, 43, "BACKSLASH"}, {0x33, 39, "SEMICOLON"}, {0x34, 40, "APOSTROPHE"},
    {0x35, 41, "GRAVE"}, {0x36, 51, "COMMA"}, {0x37, 52, "PERIOD"}, {0x38, 53, "SLASH"}, {0x64, 86, "BACKSLASH"},
  };

  private static final class Layout {
    String id;
    String languages; // " ru uk "
    Map<Integer, Key> keys; // by the letter they type; read when first needed
  }

  private final Context context;
  private final InputManager manager;
  private List<Layout> layouts;

  Layouts(Context context) {
    this.context = context;
    manager = (InputManager) context.getSystemService(Context.INPUT_SERVICE);
  }

  /** The key for a letter, from a layout for the given language if one has it; null if none does. */
  Key find(int letter, String language) throws ReflectiveOperationException, IOException {
    if (layouts == null) {
      layouts = list();
    }
    for (Layout layout : layouts) {
      if (layout.languages.contains(" " + language + " ") && keys(layout).containsKey(letter)) {
        return keys(layout).get(letter);
      }
    }
    for (Layout layout : layouts) {
      if (keys(layout).containsKey(letter)) {
        return keys(layout).get(letter);
      }
    }
    return null;
  }

  private List<Layout> list() throws ReflectiveOperationException {
    List<Layout> found = new ArrayList<>();
    for (Object item : (Object[]) InputManager.class.getMethod("getKeyboardLayouts").invoke(manager)) {
      Layout layout = new Layout();
      layout.id = (String) item.getClass().getMethod("getDescriptor").invoke(item);
      LocaleList locales = (LocaleList) item.getClass().getMethod("getLocales").invoke(item);
      StringBuilder languages = new StringBuilder(" ");
      for (int i = 0; i < locales.size(); i++) {
        languages.append(locales.get(i).getLanguage()).append(' ');
      }
      layout.languages = languages.toString();
      found.add(layout);
    }
    return found;
  }

  private Map<Integer, Key> keys(Layout layout) throws IOException {
    if (layout.keys == null) {
      layout.keys = new HashMap<>();
      // "package/receiver/name", and the package's resource of that name says what its keys type
      String[] parts = layout.id.split("/");
      try {
        Resources resources = context.getPackageManager().getResourcesForApplication(parts[0]);
        int file = resources.getIdentifier(parts[parts.length - 1], "raw", parts[0]);
        if (file != 0) {
          try (InputStream stream = resources.openRawResource(file)) {
            read(layout, new BufferedReader(new InputStreamReader(stream, StandardCharsets.UTF_8)));
          }
        }
      } catch (android.content.pm.PackageManager.NameNotFoundException e) {
        System.err.println("no keyboard layouts in " + parts[0]);
      }
    }
    return layout.keys;
  }

  // the format is at https://source.android.com/docs/core/interaction/input/key-character-map-files
  private static void read(Layout layout, BufferedReader file) throws IOException {
    Map<String, Integer> usages = new HashMap<>();
    for (Object[] key : KEYS) {
      usages.putIfAbsent((String) key[2], (Integer) key[0]);
    }
    String name = null;
    for (String line = file.readLine(); line != null; line = file.readLine()) {
      String[] words = line.trim().split("\\s+");
      if (words.length >= 4 && words[0].equals("map") && words[1].equals("key")) {
        for (Object[] key : KEYS) {
          if (String.valueOf(key[1]).equals(words[2])) {
            usages.put(words[3], (Integer) key[0]);
          }
        }
      } else if (words.length >= 3 && words[0].equals("key")) {
        name = words[1];
      } else if (words[0].equals("}")) {
        name = null;
      } else if (name != null && usages.containsKey(name)) {
        int colon = line.indexOf(':');
        int letter = colon < 0 ? 0 : letter(line.substring(colon + 1).trim());
        int usage = usages.get(name);
        if (letter == 0 || usage == MISSING_USAGE) {
          continue;
        }
        int keyCode = KeyEvent.keyCodeFromString("KEYCODE_" + name);
        for (String modifiers : line.substring(0, colon).toLowerCase(Locale.ROOT).split(",")) {
          String held = modifiers.trim();
          boolean shift = held.equals("shift") || held.equals("shift+ralt") || held.equals("ralt+shift");
          boolean altGr = held.equals("ralt") || held.equals("shift+ralt") || held.equals("ralt+shift");
          if (shift || altGr || held.equals("base")) {
            layout.keys.putIfAbsent(letter, new Key(layout.id, usage, keyCode, shift, altGr));
          }
        }
      }
    }
  }

  // 'x' or '\u0439'; 0 for anything else, such as "none"
  private static int letter(String value) {
    if (value.length() < 3 || value.charAt(0) != '\'') {
      return 0;
    }
    if (value.charAt(1) != '\\') {
      return value.codePointAt(1);
    }
    if (value.charAt(2) == 'u' && value.length() >= 7) {
      return Integer.parseInt(value.substring(3, 7), 16);
    }
    return value.charAt(2) == 'n' || value.charAt(2) == 't' ? 0 : value.charAt(2);
  }
}
