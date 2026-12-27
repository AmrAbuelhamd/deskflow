/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "phone/PhoneLink.h"

#include "base/IEventQueue.h"
#include "base/Log.h"
#include "phone/Helper.h"
#include "phone/PhoneMessages.h"

#include <QDir>
#include <QStandardPaths>

using namespace std::chrono_literals;

namespace deskflow::phone {

namespace {

constexpr auto kRetryTime = 2s;
constexpr auto kStopTime = 2s;

PhoneLink *s_instance = nullptr;

//! The adb that the developer's other tools use, since adb stops a running one of another version
QString findAdb()
{
  QStringList folders;
  for (const auto &sdk : {
           qEnvironmentVariable("ANDROID_HOME"),
           qEnvironmentVariable("ANDROID_SDK_ROOT"),
           QDir::homePath() + QStringLiteral("/Library/Android/sdk"),
           QDir::homePath() + QStringLiteral("/Android/Sdk"),
           qEnvironmentVariable("LOCALAPPDATA") + QStringLiteral("/Android/Sdk"),
       }) {
    if (!sdk.isEmpty()) {
      folders.append(sdk + QStringLiteral("/platform-tools"));
    }
  }
  folders.append({QStringLiteral("/opt/homebrew/bin"), QStringLiteral("/usr/local/bin")});
  const auto adb = QStandardPaths::findExecutable(QStringLiteral("adb"), folders);
  return adb.isEmpty() ? QStandardPaths::findExecutable(QStringLiteral("adb")) : adb;
}

//! Waits for the phone, takes the helper from the input and runs it on what follows
QStringList adbArguments()
{
  const auto command = QStringLiteral(
                           "f=/data/local/tmp/deskflow-phone.dex; head -c %1 > $f && "
                           "CLASSPATH=$f exec app_process / org.deskflow.phone.Main"
  )
                           .arg(kHelperSize);
  return {
      QStringLiteral("-d"), QStringLiteral("wait-for-usb-device"), QStringLiteral("shell"), QStringLiteral("-T"),
      command
  };
}

} // namespace

bool isSupported()
{
  return kHelperSize > 0;
}

PhoneLink::PhoneLink(IEventQueue *events) : m_events(events)
{
  s_instance = this;
  m_retry.setSingleShot(true);
  m_pause.setSingleShot(true);
#if defined(Q_OS_UNIX)
  // adb leaves its server running, which would hold on to the port that Deskflow listens on
  m_adb.setUnixProcessParameters(QProcess::UnixProcessFlag::CloseFileDescriptors);
#endif
  connect(&m_retry, &QTimer::timeout, this, &PhoneLink::update);
  connect(&m_pause, &QTimer::timeout, this, &PhoneLink::update);
  connect(&m_adb, &QProcess::readyReadStandardOutput, this, &PhoneLink::receive);
  connect(&m_adb, &QProcess::readyReadStandardError, this, &PhoneLink::logErrors);
  connect(&m_adb, &QProcess::finished, this, &PhoneLink::helperStopped);
  connect(&m_adb, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
    if (error == QProcess::FailedToStart) {
      LOG_WARN("couldn't start adb: %s", qPrintable(m_adb.errorString()));
      helperStopped();
    }
  });
  moveToThread(&m_thread);
  m_thread.start();
}

PhoneLink::~PhoneLink()
{
  stop();
  QMetaObject::invokeMethod(
      this,
      [this] {
        m_pause.stop();
        moveToThread(nullptr);
      },
      Qt::BlockingQueuedConnection
  );
  m_thread.quit();
  m_thread.wait();
  s_instance = nullptr;
}

PhoneLink *PhoneLink::instance()
{
  return s_instance;
}

void PhoneLink::start(bool on)
{
  QMetaObject::invokeMethod(this, [this, on] {
    m_started = isSupported();
    m_on = on;
    update();
  });
}

void PhoneLink::stop()
{
  QMetaObject::invokeMethod(
      this,
      [this] {
        m_started = false;
        update();
      },
      Qt::BlockingQueuedConnection
  );
}

void PhoneLink::switchOn(bool on)
{
  QMetaObject::invokeMethod(this, [this, on] {
    LOG_INFO("phone switched %s", on ? "on" : "off");
    m_on = on;
    m_pause.stop();
    update();
  });
}

void PhoneLink::pause(std::chrono::minutes duration)
{
  QMetaObject::invokeMethod(this, [this, duration] {
    LOG_INFO("phone left alone for %lld minutes", static_cast<long long>(duration.count()));
    m_pause.start(duration);
    update();
  });
}

void PhoneLink::resume()
{
  QMetaObject::invokeMethod(this, [this] {
    m_pause.stop();
    update();
  });
}

void PhoneLink::reportState()
{
  QMetaObject::invokeMethod(this, [this] {
    if (m_stateListener) {
      m_stateListener(m_state);
    }
  });
}

void PhoneLink::setStateListener(std::function<void(State)> listener)
{
  QMetaObject::invokeMethod(this, [this, listener = std::move(listener)] { m_stateListener = listener; });
}

void PhoneLink::send(const QByteArray &message)
{
  QMetaObject::invokeMethod(this, [this, message] {
    if (m_connected) {
      m_adb.write(message);
    }
  });
}

void PhoneLink::update()
{
  if (m_started && m_on && !m_pause.isActive()) {
    if (m_adb.state() == QProcess::NotRunning) {
      startHelper();
    }
    return;
  }

  m_retry.stop();
  stopHelper();
  if (!m_started) {
    setState(State::None);
  } else {
    setState(m_on ? State::Paused : State::Off);
  }
}

void PhoneLink::startHelper()
{
  const auto adb = findAdb();
  if (adb.isEmpty()) {
    setState(State::NoAdb);
    m_retry.start(kRetryTime);
    return;
  }
  setState(State::Waiting);
  m_received.clear();
  m_adb.start(adb, adbArguments());
  m_adb.write(reinterpret_cast<const char *>(kHelper), kHelperSize);
}

void PhoneLink::stopHelper()
{
  if (m_adb.state() == QProcess::NotRunning) {
    return;
  }
  if (m_connected) {
    // the helper stops when there's nothing more to read, and adb once the helper has
    m_adb.closeWriteChannel();
    if (m_adb.waitForFinished(std::chrono::milliseconds(kStopTime).count())) {
      return;
    }
    LOG_WARN("the phone didn't answer in time");
  }
  m_adb.kill();
  m_adb.waitForFinished();
}

void PhoneLink::helperStopped()
{
  if (m_connected) {
    LOG_INFO("phone disconnected");
    m_connected = false;
    m_events->addEvent(Event(EventTypes::PhoneDisconnected, this));
  }
  if (m_started && m_on && !m_pause.isActive()) {
    setState(State::Waiting);
    m_retry.start(kRetryTime);
  }
}

void PhoneLink::receive()
{
  m_received += m_adb.readAllStandardOutput();
  while (const auto message = takeMessage(m_received)) {
    if (message->type == PhoneMessageType::ScreenSize) {
      const auto size = screenSize(*message);
      LOG_DEBUG("the phone's screen is %dx%d", size.width(), size.height());
      const auto type = m_connected ? EventTypes::PhoneTurned : EventTypes::PhoneConnected;
      if (!m_connected) {
        LOG_INFO("phone connected");
        m_connected = true;
        m_lastErrors.clear();
        setState(State::Connected);
      }
      m_events->addEvent(Event(type, this, new PhoneScreen(size)));
    } else if (message->type == PhoneMessageType::Copied) {
      m_events->addEvent(Event(EventTypes::PhoneCopied, this, new PhoneText(message->content.toStdString())));
    }
  }
}

void PhoneLink::logErrors()
{
  // once, as adb says the same each time it's tried again
  if (const auto errors = m_adb.readAllStandardError().trimmed(); errors != m_lastErrors) {
    m_lastErrors = errors;
    LOG_WARN("phone: %s", errors.constData());
  }
}

void PhoneLink::setState(State state)
{
  if (m_state != state) {
    m_state = state;
    reportState();
  }
}

} // namespace deskflow::phone
