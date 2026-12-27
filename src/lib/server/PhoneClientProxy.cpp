/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/PhoneClientProxy.h"

#include "base/IEventQueue.h"
#include "base/Log.h"
#include "phone/PhoneKeys.h"
#include "phone/PhoneLink.h"
#include "phone/PhoneMessages.h"

#include <algorithm>

using namespace deskflow::phone;

namespace {

// Android passes copied text between apps in one piece of at most 1 MB, two bytes per character
constexpr size_t kMaxText = 256 * 1024;

} // namespace

PhoneClientProxy::PhoneClientProxy(PhoneLink &link, QSize screen, std::function<uint32_t()> seqNum, IEventQueue *events)
    : BaseClientProxy(kScreenName),
      m_link(link),
      m_seqNum(std::move(seqNum)),
      m_events(events),
      m_screen(screen),
      m_x(screen.width() / 2),
      m_y(screen.height() / 2)
{
  m_events->addHandler(EventTypes::PhoneTurned, &m_link, [this](const Event &event) {
    turned(static_cast<const PhoneScreen *>(event.getDataObject())->size);
  });
  m_events->addHandler(EventTypes::PhoneCopied, &m_link, [this](const Event &event) {
    copied(static_cast<const PhoneText *>(event.getDataObject())->text);
  });
  m_events->addHandler(EventTypes::PhoneDisconnected, &m_link, [this](const Event &) {
    // before anything else, as the phone may be back already and the server takes only one. This deletes the object.
    m_events->addEvent(
        Event(EventTypes::ClientProxyDisconnected, getEventTarget(), nullptr, Event::EventFlags::DeliverImmediately)
    );
  });
}

PhoneClientProxy::~PhoneClientProxy()
{
  using enum EventTypes;
  m_events->removeHandler(PhoneTurned, &m_link);
  m_events->removeHandler(PhoneCopied, &m_link);
  m_events->removeHandler(PhoneDisconnected, &m_link);
}

void *PhoneClientProxy::getEventTarget() const
{
  return static_cast<IComputer *>(const_cast<PhoneClientProxy *>(this));
}

bool PhoneClientProxy::getClipboard(ClipboardID id, IClipboard *clipboard) const
{
  return id == kClipboardClipboard && Clipboard::copy(clipboard, &m_clipboard);
}

void PhoneClientProxy::getShape(int32_t &x, int32_t &y, int32_t &width, int32_t &height) const
{
  x = 0;
  y = 0;
  width = m_screen.width();
  height = m_screen.height();
}

void PhoneClientProxy::getCursorPos(int32_t &x, int32_t &y) const
{
  x = m_x;
  y = m_y;
}

void PhoneClientProxy::enter(int32_t xAbs, int32_t yAbs, uint32_t, KeyModifierMask, bool)
{
  mouseMove(xAbs, yAbs);
}

bool PhoneClientProxy::leave()
{
  m_link.send(leaveMessage());
  return true;
}

void PhoneClientProxy::setClipboard(ClipboardID id, const IClipboard *clipboard)
{
  if (id != kClipboardClipboard || !m_clipboardDirty) {
    return;
  }
  m_clipboardDirty = false;

  Clipboard::copy(&m_clipboard, clipboard);
  if (!m_clipboard.open(0)) {
    return;
  }
  const auto text = m_clipboard.has(IClipboard::Format::Text) ? m_clipboard.get(IClipboard::Format::Text) : "";
  m_clipboard.close();

  if (text.size() > kMaxText) {
    LOG_INFO("the copied text is too long for the phone");
  } else if (!text.empty()) {
    LOG_DEBUG("sending the copied text to the phone");
    m_link.send(clipboardMessage(text));
  }
}

void PhoneClientProxy::grabClipboard(ClipboardID id)
{
  setClipboardDirty(id, true);
}

void PhoneClientProxy::setClipboardDirty(ClipboardID id, bool dirty)
{
  if (id == kClipboardClipboard) {
    m_clipboardDirty = dirty;
  }
}

void PhoneClientProxy::keyDown(KeyID id, KeyModifierMask mask, KeyButton button, const std::string &language)
{
  if (const auto key = phoneKey(id, mask)) {
    m_link.send(keyDownMessage(button, *key, language));
  }
}

void PhoneClientProxy::keyRepeat(KeyID, KeyModifierMask, int32_t count, KeyButton button, const std::string &)
{
  m_link.send(keyRepeatMessage(button, static_cast<uint16_t>(count)));
}

void PhoneClientProxy::keyUp(KeyID, KeyModifierMask, KeyButton button)
{
  m_link.send(keyUpMessage(button));
}

void PhoneClientProxy::mouseDown(ButtonID id)
{
  m_link.send(buttonMessage(id, true));
}

void PhoneClientProxy::mouseUp(ButtonID id)
{
  m_link.send(buttonMessage(id, false));
}

void PhoneClientProxy::mouseMove(int32_t xAbs, int32_t yAbs)
{
  moveTo(xAbs, yAbs);
  m_link.send(moveMessage(xFraction(), yFraction()));
}

void PhoneClientProxy::mouseRelativeMove(int32_t xRel, int32_t yRel)
{
  mouseMove(m_x + xRel, m_y + yRel);
}

void PhoneClientProxy::mouseWheel(int32_t xDelta, int32_t yDelta)
{
  m_link.send(wheelMessage(xDelta, yDelta));
}

void PhoneClientProxy::close(const char *) const
{
  m_events->addEvent(Event(EventTypes::ClientProxyDisconnected, getEventTarget()));
}

void PhoneClientProxy::moveTo(int32_t x, int32_t y)
{
  m_x = std::clamp(x, 0, m_screen.width() - 1);
  m_y = std::clamp(y, 0, m_screen.height() - 1);
}

double PhoneClientProxy::xFraction() const
{
  return static_cast<double>(m_x) / (m_screen.width() - 1);
}

double PhoneClientProxy::yFraction() const
{
  return static_cast<double>(m_y) / (m_screen.height() - 1);
}

void PhoneClientProxy::turned(QSize screen)
{
  // Android keeps the pointer at the same fractions of the screen
  const auto x = static_cast<int32_t>(xFraction() * (screen.width() - 1));
  const auto y = static_cast<int32_t>(yFraction() * (screen.height() - 1));
  m_screen = screen;
  moveTo(x, y);
  m_events->addEvent(Event(EventTypes::ComputerShapeChanged, getEventTarget()));
}

void PhoneClientProxy::copied(const std::string &text)
{
  if (!m_clipboard.open(0)) {
    return;
  }
  m_clipboard.empty();
  m_clipboard.add(IClipboard::Format::Text, text);
  m_clipboard.close();

  for (const auto type : {EventTypes::ClipboardGrabbed, EventTypes::ClipboardChanged}) {
    auto *info = static_cast<ClipboardInfo *>(malloc(sizeof(ClipboardInfo)));
    info->m_id = kClipboardClipboard;
    info->m_sequenceNumber = m_seqNum();
    m_events->addEvent(Event(type, getEventTarget(), info));
  }
}
