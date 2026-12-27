/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "base/Event.h"
#include "common/Enums.h"

#include <QObject>
#include <QProcess>
#include <QSize>
#include <QThread>
#include <QTimer>

#include <chrono>
#include <functional>
#include <optional>
#include <string>

class IEventQueue;

namespace deskflow::phone {

//! What the phone is called in the server's layout
inline constexpr char kScreenName[] = "Phone";

//! False if Deskflow was built without the helper that runs on the phone
bool isSupported();

struct PhoneScreen : public EventData
{
  explicit PhoneScreen(QSize size) : size(size)
  {
  }
  QSize size;
};

struct PhoneText : public EventData
{
  explicit PhoneText(std::string text) : text(std::move(text))
  {
  }
  std::string text;
};

//! The Android phone plugged into this computer, used as a screen of the server.
//!
//! Nothing is installed on the phone. A small helper is copied to it and started over adb, which
//! has the right to press keys and add a pointer there; it stops when this does or when the cable
//! is pulled out. While it's switched on, it comes back by itself.
//!
//! What happens on the phone is sent to the event queue, with this as the target:
//! - PhoneConnected and PhoneTurned, with a PhoneScreen
//! - PhoneCopied, with a PhoneText
//! - PhoneDisconnected
class PhoneLink : public QObject
{
public:
  using State = deskflow::core::PhoneState;

  explicit PhoneLink(IEventQueue *events);
  ~PhoneLink() override;

  //! The server's one, if this is a server
  static PhoneLink *instance();

  //! The server started. It's switched on or off like this until the menu's switch is used.
  void start(bool on);

  //! The server stopped. Returns once the helper has.
  void stop();

  //! The menu's switch. Also ends a pause.
  void switchOn(bool on);

  //! Leaves the phone alone for a while, e.g. to test an app on it
  void pause(std::chrono::minutes duration);

  //! Ends a pause
  void resume();

  //! Tells the listener the state again
  void reportState();

  //! Called on another thread with each change
  void setStateListener(std::function<void(State state)> listener);

  //! Sends a message to the phone, if it's connected
  virtual void send(const QByteArray &message);

private:
  bool isWanted() const;
  void update();
  void startHelper();
  void stopHelper();
  void helperStopped();
  void receive();
  void readErrors();
  void logErrors();
  void setState(State state);

  IEventQueue *m_events;
  std::function<void(State)> m_stateListener;

  // all of these belong to the thread
  QThread m_thread;
  QProcess m_adb{this};
  QTimer m_retry{this};
  QTimer m_pause{this};
  QByteArray m_received;
  QByteArray m_errors;
  QByteArray m_lastErrors;
  State m_state = State::None;
  bool m_started = false;
  std::optional<bool> m_on;
  bool m_connected = false;
};

} // namespace deskflow::phone
