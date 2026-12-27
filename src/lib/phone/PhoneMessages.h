/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "phone/PhoneKeys.h"

#include <QByteArray>
#include <QSize>

#include <cstdint>
#include <optional>
#include <string>

//! What this computer and the helper on the phone tell each other. A message is its type (1 byte),
//! the length of its content (4 bytes) and its content, all big-endian; Main.java has the other end.
namespace deskflow::phone {

//! Shows the pointer there; positions are fractions of the phone's screen
QByteArray enterMessage(double x, double y);

//! Hides the pointer and releases every key and button
QByteArray leaveMessage();

QByteArray moveMessage(double x, double y);
QByteArray buttonMessage(uint8_t button, bool down);
QByteArray wheelMessage(int32_t xDelta, int32_t yDelta);

//! The button tells the keys apart until they're released, and the language helps to find a letter
QByteArray keyDownMessage(uint16_t button, const PhoneKey &key, const std::string &language);

QByteArray keyRepeatMessage(uint16_t button, uint16_t count);
QByteArray keyUpMessage(uint16_t button);
QByteArray clipboardMessage(const std::string &text);

enum class PhoneMessageType : uint8_t
{
  ScreenSize = 1,
  Copied
};

struct PhoneMessage
{
  PhoneMessageType type;
  QByteArray content;
};

//! Takes the next whole message out of what the phone sent
std::optional<PhoneMessage> takeMessage(QByteArray &received);

//! Reads a ScreenSize message
QSize screenSize(const PhoneMessage &message);

} // namespace deskflow::phone
