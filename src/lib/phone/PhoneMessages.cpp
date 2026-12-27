/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "phone/PhoneMessages.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>
#include <cmath>

namespace deskflow::phone {

namespace {

enum class Type : uint8_t
{
  Enter = 1,
  Leave,
  Move,
  Button,
  Wheel,
  KeyDown,
  KeyRepeat,
  KeyUp,
  SetClipboard
};

constexpr qsizetype kHeaderSize = 5;

QByteArray message(Type type, const QByteArray &content)
{
  QByteArray bytes;
  QDataStream stream(&bytes, QIODevice::WriteOnly);
  stream << static_cast<quint8>(type) << static_cast<quint32>(content.size());
  return bytes + content;
}

template <typename... Fields> QByteArray fields(Fields... values)
{
  QByteArray bytes;
  QDataStream stream(&bytes, QIODevice::WriteOnly);
  (stream << ... << values);
  return bytes;
}

QByteArray position(double x, double y)
{
  const auto fraction = [](double value) {
    return static_cast<quint16>(std::lround(std::clamp(value, 0.0, 1.0) * 0xffff));
  };
  return fields(fraction(x), fraction(y));
}

} // namespace

QByteArray enterMessage(double x, double y)
{
  return message(Type::Enter, position(x, y));
}

QByteArray leaveMessage()
{
  return message(Type::Leave, {});
}

QByteArray moveMessage(double x, double y)
{
  return message(Type::Move, position(x, y));
}

QByteArray buttonMessage(uint8_t button, bool down)
{
  return message(Type::Button, fields(quint8{button}, static_cast<quint8>(down ? 1 : 0)));
}

QByteArray wheelMessage(int32_t xDelta, int32_t yDelta)
{
  return message(Type::Wheel, fields(qint32{xDelta}, qint32{yDelta}));
}

QByteArray keyDownMessage(uint16_t button, const PhoneKey &key, const std::string &language)
{
  const auto content = fields(quint16{button}, qint32{key.keyCode}, static_cast<quint32>(key.letter), qint32{key.meta});
  return message(Type::KeyDown, content + QByteArray::fromStdString(language));
}

QByteArray keyRepeatMessage(uint16_t button, uint16_t count)
{
  return message(Type::KeyRepeat, fields(quint16{button}, quint16{count}));
}

QByteArray keyUpMessage(uint16_t button)
{
  return message(Type::KeyUp, fields(quint16{button}));
}

QByteArray clipboardMessage(const std::string &text)
{
  return message(Type::SetClipboard, QByteArray::fromStdString(text));
}

std::optional<PhoneMessage> takeMessage(QByteArray &received)
{
  if (received.size() < kHeaderSize) {
    return std::nullopt;
  }
  QDataStream stream(received);
  quint8 type = 0;
  quint32 size = 0;
  stream >> type >> size;
  if (received.size() - kHeaderSize < static_cast<qsizetype>(size)) {
    return std::nullopt;
  }
  PhoneMessage taken{static_cast<PhoneMessageType>(type), received.mid(kHeaderSize, size)};
  received.remove(0, kHeaderSize + static_cast<qsizetype>(size));
  return taken;
}

QSize screenSize(const PhoneMessage &message)
{
  QDataStream stream(message.content);
  qint32 width = 0;
  qint32 height = 0;
  stream >> width >> height;
  return {width, height};
}

} // namespace deskflow::phone
