/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "PhoneClientProxyTests.h"

#include "../deskflow/MockEventQueue.h"
#include "phone/PhoneLink.h"
#include "phone/PhoneMessages.h"
#include "server/PhoneClientProxy.h"

#include <map>
#include <vector>

using namespace deskflow::phone;

namespace {

struct Sent
{
  EventTypes type;
  uint32_t seqNum;
  bool atOnce;
};

//! Keeps what's sent to the server, and passes on what comes from the phone
class Events : public MockEventQueue
{
public:
  void addHandler(EventTypes type, void *, const EventHandler &handler) override
  {
    m_handlers[type] = handler;
  }

  void removeHandler(EventTypes type, void *) override
  {
    m_handlers.erase(type);
  }

  void addEvent(Event &&event) override
  {
    const auto *info = static_cast<const IComputer::ClipboardInfo *>(event.getData());
    const auto atOnce = (event.getFlags() & Event::EventFlags::DeliverImmediately) != 0;
    sent.push_back({event.getType(), info != nullptr ? info->m_sequenceNumber : 0, atOnce});
    Event::deleteData(event);
  }

  void fromPhone(EventTypes type, EventData *data = nullptr)
  {
    const Event event(type, nullptr, data);
    m_handlers.at(type)(event);
    Event::deleteData(event);
  }

  bool hasHandlers() const
  {
    return !m_handlers.empty();
  }

  std::vector<Sent> sent;

private:
  std::map<EventTypes, EventHandler> m_handlers;
};

class Link : public PhoneLink
{
public:
  using PhoneLink::PhoneLink;

  void send(const QByteArray &message) override
  {
    m_sent.push_back(message);
  }

  std::vector<QByteArray> take()
  {
    return std::exchange(m_sent, {});
  }

private:
  std::vector<QByteArray> m_sent;
};

struct Fixture
{
  Events events;
  Link link{&events};
  PhoneClientProxy phone{link, QSize(401, 801), [] { return 7; }, &events};

  std::pair<int, int> position() const
  {
    int32_t x = 0;
    int32_t y = 0;
    phone.getCursorPos(x, y);
    return {x, y};
  }
};

std::string textOf(const Clipboard &clipboard)
{
  clipboard.open(0);
  const auto text = clipboard.get(IClipboard::Format::Text);
  clipboard.close();
  return text;
}

void setText(Clipboard &clipboard, const std::string &text)
{
  clipboard.open(0);
  clipboard.empty();
  clipboard.add(IClipboard::Format::Text, text);
  clipboard.close();
}

using Messages = std::vector<QByteArray>;

} // namespace

void PhoneClientProxyTests::initTestCase()
{
  m_arch.init();
  m_log.setFilter(LogLevel::Level::Debug);
}

void PhoneClientProxyTests::movesWithinTheScreen()
{
  Fixture f;
  int32_t x = -1;
  int32_t y = -1;
  int32_t width = 0;
  int32_t height = 0;
  f.phone.getShape(x, y, width, height);
  QCOMPARE(QRect(x, y, width, height), QRect(0, 0, 401, 801));

  f.phone.enter(0, 400, 1, 0, false);
  f.phone.mouseMove(400, 800);
  f.phone.mouseRelativeMove(10, -1000);
  QVERIFY(f.link.take() == (Messages{moveMessage(0, 0.5), moveMessage(1, 1), moveMessage(1, 0)}));
  QCOMPARE(f.position(), std::pair(400, 0));

  QVERIFY(f.phone.leave());
  QVERIFY(f.link.take() == Messages{leaveMessage()});
}

void PhoneClientProxyTests::keepsThePointersPlaceWhenTurned()
{
  Fixture f;
  f.phone.mouseMove(100, 600);
  f.events.fromPhone(EventTypes::PhoneTurned, new PhoneScreen(QSize(801, 401)));
  QCOMPARE(f.position(), std::pair(200, 300));
  QCOMPARE(f.events.sent.size(), size_t{1});
  QCOMPARE(f.events.sent[0].type, EventTypes::ComputerShapeChanged);
}

void PhoneClientProxyTests::sharesCopiedText()
{
  Fixture f;

  // to the phone, once
  Clipboard clipboard;
  setText(clipboard, "from the computer");
  f.phone.setClipboard(kClipboardClipboard, &clipboard);
  f.phone.setClipboard(kClipboardClipboard, &clipboard);
  QVERIFY(f.link.take() == Messages{clipboardMessage("from the computer")});
  f.phone.grabClipboard(kClipboardClipboard);
  f.phone.setClipboard(kClipboardClipboard, &clipboard);
  QVERIFY(f.link.take() == Messages{clipboardMessage("from the computer")});

  // pictures and the like, and what's too long, don't go there
  Clipboard withoutText;
  Clipboard tooLong;
  setText(tooLong, std::string(1024 * 1024, 'x'));
  for (const auto *other : {&withoutText, &tooLong}) {
    f.phone.grabClipboard(kClipboardClipboard);
    f.phone.setClipboard(kClipboardClipboard, other);
    QVERIFY(f.link.take().empty());
  }

  // from the phone, also when the pointer is somewhere else
  f.events.fromPhone(EventTypes::PhoneCopied, new PhoneText("from the phone"));
  QCOMPARE(f.events.sent.size(), size_t{2});
  QCOMPARE(f.events.sent[0].type, EventTypes::ClipboardGrabbed);
  QCOMPARE(f.events.sent[0].seqNum, uint32_t{7});
  QCOMPARE(f.events.sent[1].type, EventTypes::ClipboardChanged);
  QCOMPARE(f.events.sent[1].seqNum, uint32_t{7});
  Clipboard copied;
  QVERIFY(f.phone.getClipboard(kClipboardClipboard, &copied));
  QCOMPARE(textOf(copied), "from the phone");
}

void PhoneClientProxyTests::ignoresKeysWithoutUse()
{
  Fixture f;
  f.phone.keyDown(kKeyShift_L, KeyModifierShift, 1, "en");
  QVERIFY(f.link.take().empty());

  f.phone.keyDown('A', KeyModifierShift, 2, "en");
  QCOMPARE(f.link.take().size(), size_t{1});
}

void PhoneClientProxyTests::disconnects()
{
  {
    Fixture f;
    f.events.fromPhone(EventTypes::PhoneDisconnected);
    QCOMPARE(f.events.sent.size(), size_t{1});
    QCOMPARE(f.events.sent[0].type, EventTypes::ClientProxyDisconnected);
    QVERIFY(f.events.sent[0].atOnce); // or the phone couldn't connect again before the server knows
  }

  Events events;
  Link link(&events);
  auto phone = std::make_unique<PhoneClientProxy>(link, QSize(401, 801), [] { return 7; }, &events);
  QVERIFY(events.hasHandlers());
  phone.reset();
  QVERIFY(!events.hasHandlers());
}

QTEST_MAIN(PhoneClientProxyTests)
