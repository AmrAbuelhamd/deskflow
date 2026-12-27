/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "PhoneKeysTests.h"

#include "phone/PhoneKeys.h"

using namespace deskflow::phone;

namespace {

// from Android's KeyEvent
constexpr int32_t kShift = 0x41;
constexpr int32_t kCtrl = 0x3000;

} // namespace

void PhoneKeysTests::typesCharacters()
{
  QVERIFY(phoneKey('a', 0) == (PhoneKey{0, U'a', 0}));
  QVERIFY(phoneKey('A', KeyModifierShift) == (PhoneKey{0, U'A', kShift}));
  QVERIFY(phoneKey(0x0439, 0) == (PhoneKey{0, U'\u0439', 0}));
  QVERIFY(phoneKey(0x1F600, 0) == (PhoneKey{0, U'\U0001F600', 0}));

  // the number pad types, whatever the phone thinks of Num Lock
  QVERIFY(phoneKey(kKeyKP_0, KeyModifierNumLock) == (PhoneKey{0, U'0', 0}));
  QVERIFY(phoneKey(kKeyKP_9, 0) == (PhoneKey{0, U'9', 0}));
  QVERIFY(phoneKey(kKeyKP_Decimal, 0) == (PhoneKey{0, U'.', 0}));
}

void PhoneKeysTests::pressesKeys()
{
  QVERIFY(phoneKey(kKeyReturn, 0) == (PhoneKey{66, 0, 0}));
  QVERIFY(phoneKey(kKeyBackSpace, 0) == (PhoneKey{67, 0, 0}));
  QVERIFY(phoneKey(kKeyEscape, 0) == phoneKey(kKeyWWWBack, 0));
  QVERIFY(phoneKey(kKeyKP_Left, 0) == phoneKey(kKeyLeft, 0));
  QVERIFY(phoneKey(kKeyLeftTab, 0) == phoneKey(kKeyTab, KeyModifierShift));
  QVERIFY(phoneKey(kKeyF1, 0) == (PhoneKey{131, 0, 0}));
  QVERIFY(phoneKey(kKeyF12, 0) == (PhoneKey{142, 0, 0}));
}

void PhoneKeysTests::holdsModifiers()
{
  QVERIFY(phoneKey(kKeyLeft, KeyModifierShift) == (PhoneKey{21, 0, kShift}));
  QVERIFY(phoneKey('c', KeyModifierControl) == (PhoneKey{0, U'c', kCtrl}));

  // Command on a Mac
  QVERIFY(phoneKey('c', KeyModifierSuper) == phoneKey('c', KeyModifierControl));
  QVERIFY(phoneKey('c', KeyModifierSuper | KeyModifierControl) == phoneKey('c', KeyModifierControl));

  // locks aren't held
  QVERIFY(phoneKey('c', KeyModifierCapsLock | KeyModifierNumLock) == phoneKey('c', 0));
}

void PhoneKeysTests::ignoresTheRest()
{
  QVERIFY(!phoneKey(kKeyNone, 0));
  QVERIFY(!phoneKey(kKeyShift_L, KeyModifierShift));
  QVERIFY(!phoneKey(kKeySuper_R, KeyModifierSuper));
  QVERIFY(!phoneKey(kKeyCapsLock, 0));
  QVERIFY(!phoneKey(kKeyF13, 0));
}

QTEST_MAIN(PhoneKeysTests)
