/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "PhoneMessagesTests.h"

#include "phone/PhoneMessages.h"

using namespace deskflow::phone;

void PhoneMessagesTests::writesWhatThePhoneReads()
{
  QCOMPARE(enterMessage(0, 1).toHex(' '), "01 00 00 00 04 00 00 ff ff");
  QCOMPARE(leaveMessage().toHex(' '), "02 00 00 00 00");
  QCOMPARE(moveMessage(0.5, -1).toHex(' '), "03 00 00 00 04 80 00 00 00");
  QCOMPARE(buttonMessage(1, true).toHex(' '), "04 00 00 00 02 01 01");
  QCOMPARE(wheelMessage(0, -120).toHex(' '), "05 00 00 00 08 00 00 00 00 ff ff ff 88");
  QCOMPARE(
      keyDownMessage(3, {0, U'\u0439', 0x3000}, "ru").toHex(' '),
      "06 00 00 00 10 00 03 00 00 00 00 00 00 04 39 00 00 30 00 72 75"
  );
  QCOMPARE(keyRepeatMessage(3, 2).toHex(' '), "07 00 00 00 04 00 03 00 02");
  QCOMPARE(keyUpMessage(3).toHex(' '), "08 00 00 00 02 00 03");
  QCOMPARE(clipboardMessage("hi").toHex(' '), "09 00 00 00 02 68 69");
}

void PhoneMessagesTests::readsWhatThePhoneWrites()
{
  const auto sent = QByteArray::fromHex("01 00000008 00000189 00000353 02 00000002 6869");

  // in any pieces
  QByteArray received;
  std::vector<PhoneMessage> messages;
  for (const char byte : sent) {
    received += byte;
    while (const auto message = takeMessage(received)) {
      messages.push_back(*message);
    }
  }
  QVERIFY(received.isEmpty());
  QCOMPARE(messages.size(), size_t{2});
  QCOMPARE(messages[0].type, PhoneMessageType::ScreenSize);
  QCOMPARE(screenSize(messages[0]), QSize(393, 851));
  QCOMPARE(messages[1].type, PhoneMessageType::Copied);
  QCOMPARE(messages[1].content, "hi");
}

QTEST_MAIN(PhoneMessagesTests)
