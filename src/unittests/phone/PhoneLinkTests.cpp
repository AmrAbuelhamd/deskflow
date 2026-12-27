/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "PhoneLinkTests.h"

#include "../deskflow/MockEventQueue.h"
#include "base/ILogOutputter.h"
#include "phone/Helper.h"
#include "phone/PhoneLink.h"
#include "phone/PhoneMessages.h"

#include <QDir>
#include <QFile>

#include <atomic>
#include <mutex>
#include <string>

#if defined(Q_OS_UNIX)
#include <unistd.h>
#endif

using namespace deskflow::phone;
using namespace std::chrono_literals;
using State = PhoneLink::State;

namespace {

// Stands in for adb and the phone: takes the helper, says how big the screen is and that "hi" was
// copied, then writes down what it's told until the computer hangs up, or a file says it's unplugged
const auto kAdb = QStringLiteral(R"sh(#!/bin/sh
cd "$(dirname "$0")"
[ -e /dev/fd/99 ] && echo inherited > inherited
if [ -e broken ]; then
  echo "one line" >&2; sleep 0.1; echo "and another" >&2
  echo "failed" >> failures
  exit 1
fi
head -c %1 > helper
printf '\001\000\000\000\010\000\000\001\211\000\000\003\123'
printf '\002\000\000\000\002hi'
if [ -e unplugged ]; then rm unplugged; exit 1; fi
cat > told
echo stopped > stopped
)sh");

class Events : public MockEventQueue
{
public:
  void addEvent(Event &&event) override
  {
    std::scoped_lock lock{m_mutex};
    if (event.getType() == EventTypes::PhoneConnected) {
      const auto size = static_cast<const PhoneScreen *>(event.getDataObject())->size;
      m_seen.append(QStringLiteral("connected %1x%2").arg(size.width()).arg(size.height()));
    } else if (event.getType() == EventTypes::PhoneCopied) {
      m_seen.append("copied " + QString::fromStdString(static_cast<const PhoneText *>(event.getDataObject())->text));
    } else if (event.getType() == EventTypes::PhoneDisconnected) {
      m_seen.append("disconnected");
    }
    Event::deleteData(event);
  }

  QStringList take()
  {
    std::scoped_lock lock{m_mutex};
    return std::exchange(m_seen, {});
  }

  qsizetype count() const
  {
    std::scoped_lock lock{m_mutex};
    return m_seen.size();
  }

private:
  mutable std::mutex m_mutex;
  QStringList m_seen;
};

//! Counts the lines in the log about what went wrong on the phone
class Errors : public ILogOutputter
{
public:
  void open(const QString &) override
  {
    // do nothing
  }

  void close() override
  {
    // do nothing
  }

  bool write(LogLevel::Level, const QString &message) override
  {
    if (message.contains("one line\nand another")) {
      ++count;
    }
    return true;
  }

  std::atomic<int> count = 0;
};

const QStringList kConnected = {"connected 393x851", "copied hi"};

} // namespace

QByteArray PhoneLinkTests::phoneFile(const char *name) const
{
  QFile file(m_sdk->filePath(QStringLiteral("platform-tools/") + name));
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void PhoneLinkTests::initTestCase()
{
  m_arch.init();
  m_log.setFilter(LogLevel::Level::Debug);
#if defined(Q_OS_WIN)
  QSKIP("the stand-in for adb is a shell script");
#endif
  if (!isSupported()) {
    QSKIP("built without the phone's helper");
  }
}

void PhoneLinkTests::init()
{
  m_sdk = std::make_unique<QTemporaryDir>();
  QVERIFY(QDir(m_sdk->path()).mkdir("platform-tools"));
  QFile adb(m_sdk->filePath("platform-tools/adb"));
  QVERIFY(adb.open(QIODevice::WriteOnly));
  adb.write(kAdb.arg(kHelperSize).toUtf8());
  adb.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
  qputenv("ANDROID_HOME", m_sdk->path().toUtf8());
}

void PhoneLinkTests::sendsAndReceives()
{
  Events events;
  PhoneLink link(&events);
  link.send(leaveMessage()); // goes nowhere
  link.start(true);
  QTRY_COMPARE(events.count(), 2);
  QCOMPARE(events.take(), kConnected);
  QCOMPARE(phoneFile("helper"), QByteArray(reinterpret_cast<const char *>(kHelper), kHelperSize));

  link.send(moveMessage(0, 0));
  link.send(moveMessage(1, 1));
  link.stop();

  // the phone was told everything and is done by the time stop() returns
  QCOMPARE(events.take(), QStringList{"disconnected"});
  QCOMPARE(phoneFile("told"), moveMessage(0, 0) + moveMessage(1, 1));
  QCOMPARE(phoneFile("stopped"), "stopped\n");
}

void PhoneLinkTests::keepsDeskflowsPortFromAdb()
{
#if defined(Q_OS_UNIX)
  QCOMPARE(dup2(STDERR_FILENO, 99), 99); // as open as a socket that Deskflow listens on
  Events events;
  PhoneLink link(&events);
  link.start(true);
  QTRY_COMPARE(events.count(), 2);
  close(99);
  QCOMPARE(phoneFile("inherited"), "");
#endif
}

void PhoneLinkTests::comesBackAfterTheCableWasOut()
{
  QFile unplugged(m_sdk->filePath("platform-tools/unplugged"));
  QVERIFY(unplugged.open(QIODevice::WriteOnly));

  Events events;
  PhoneLink link(&events);
  link.start(true);
  QTRY_COMPARE(events.count(), 5);
  QCOMPARE(events.take(), kConnected + QStringList{"disconnected"} + kConnected);
}

void PhoneLinkTests::leavesThePhoneAloneForAWhile()
{
  Events events;
  PhoneLink link(&events);
  std::atomic<State> state = State::None;
  link.setStateListener([&state](State now) { state = now; });
  QCOMPARE(PhoneLink::instance(), &link);

  link.start(true);
  QTRY_COMPARE(state.load(), State::Connected);
  link.pause(1min);
  QTRY_COMPARE(state.load(), State::Paused);
  QCOMPARE(phoneFile("stopped"), "stopped\n");

  // it lasts even when the server starts again, e.g. after a sleep
  link.stop();
  QTRY_COMPARE(state.load(), State::None);
  link.start(true);
  QTRY_COMPARE(state.load(), State::Paused);

  link.resume();
  QTRY_COMPARE(state.load(), State::Connected);
}

void PhoneLinkTests::switchesOnAndOff()
{
  Events events;
  PhoneLink link(&events);
  std::atomic<State> state = State::None;
  std::atomic<int> reports = 0;
  link.setStateListener([&state, &reports](State now) {
    state = now;
    ++reports;
  });

  link.start(false);
  QTRY_COMPARE(state.load(), State::Off);
  link.resume(); // only ends a pause
  link.reportState();
  QTRY_COMPARE(reports.load(), 2);
  QCOMPARE(state.load(), State::Off);

  link.pause(1min);
  link.switchOn(true); // the user's word counts more
  QTRY_COMPARE(state.load(), State::Connected);
  link.switchOn(false);
  QTRY_COMPARE(state.load(), State::Off);

  // the switch lasts when the server starts again, e.g. after a sleep, whatever the setting was at first
  link.stop();
  QTRY_COMPARE(state.load(), State::None);
  link.start(true);
  QTRY_COMPARE(state.load(), State::Off);
}

void PhoneLinkTests::saysTheSameErrorOnce()
{
  QFile broken(m_sdk->filePath("platform-tools/broken"));
  QVERIFY(broken.open(QIODevice::WriteOnly));
  auto *errors = new Errors;
  m_log.insert(errors);

  Events events;
  PhoneLink link(&events);
  link.start(true);
  QTRY_COMPARE(phoneFile("failures"), "failed\nfailed\n");
  link.stop();
  QCOMPARE(errors->count.load(), 1);
  m_log.remove(errors);
  delete errors;
}

QTEST_GUILESS_MAIN(PhoneLinkTests)
