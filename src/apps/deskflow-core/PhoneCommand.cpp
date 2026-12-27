/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "PhoneCommand.h"

#include "common/Constants.h"
#include "common/Enums.h"
#include "common/ExitCodes.h"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QLocalSocket>
#include <QMetaEnum>
#include <QTextStream>

#include <optional>

using deskflow::core::PhoneState;

namespace {

const auto kUsage = QStringLiteral(
                        "Usage: %1 phone off [minutes]|on|status\n"
                        "  off     leave the phone alone, for 120 minutes unless told otherwise\n"
                        "  on      end that\n"
                        "  status  say whether the phone is in use\n"
)
                        .arg(kCoreBinName);
constexpr int kDefaultMinutes = 120;
constexpr int kConnectTime = 2000;
constexpr int kAnswerTime = 10000; // stopping the helper on the phone may take a few seconds

QString describe(PhoneState state)
{
  using enum PhoneState;
  switch (state) {
  case Off:
    return QStringLiteral("The phone is switched off in Deskflow's menu.");
  case Paused:
    return QStringLiteral("Deskflow leaves the phone alone for now.");
  case NoAdb:
    return QStringLiteral("The phone is switched on, but adb wasn't found.");
  case Waiting:
    return QStringLiteral("The phone is switched on, but not connected.");
  case Connected:
    return QStringLiteral("The phone is switched on and connected.");
  default:
    return QStringLiteral("Deskflow isn't using a phone.");
  }
}

//! Reads what the core says until it's something to wait for
std::optional<PhoneState> waitForState(QLocalSocket &socket, bool waitUntilUnused)
{
  const QDeadlineTimer deadline(kAnswerTime);
  while (socket.canReadLine() || socket.waitForReadyRead(static_cast<int>(deadline.remainingTime()))) {
    const auto line = QString::fromUtf8(socket.readLine()).trimmed();
    if (!line.startsWith(QStringLiteral("phone="))) {
      continue;
    }
    bool ok = false;
    const auto state = static_cast<PhoneState>(
        QMetaEnum::fromType<PhoneState>().keyToValue(line.section('=', 1).toUtf8().constData(), &ok)
    );
    const auto isUnused = state == PhoneState::None || state == PhoneState::Off || state == PhoneState::Paused;
    if (ok && (isUnused || !waitUntilUnused)) {
      return state;
    }
  }
  return std::nullopt;
}

} // namespace

int runPhoneCommand(int argc, char **argv)
{
  QCoreApplication app(argc, argv);
  QTextStream out(stdout);
  const auto args = QCoreApplication::arguments().mid(2);
  const auto command = args.value(0);
  const auto isOff = command == QStringLiteral("off");

  QByteArray message;
  if (isOff && args.size() <= 2) {
    bool ok = true;
    const auto minutes = args.size() == 2 ? args.at(1).toInt(&ok) : kDefaultMinutes;
    if (ok && minutes > 0) {
      message = "phonePause=" + QByteArray::number(minutes);
    }
  } else if (command == QStringLiteral("on") && args.size() == 1) {
    message = "phoneResume";
  } else if (command == QStringLiteral("status") && args.size() == 1) {
    message = "phoneQuery";
  }
  if (message.isEmpty()) {
    out << kUsage;
    return s_exitArgs;
  }

#if defined(Q_OS_MACOS)
  // the running Deskflow has the one that macOS gives to apps
  qunsetenv("TMPDIR");
#endif
  QLocalSocket socket;
  socket.connectToServer(kCoreIpcName);
  if (!socket.waitForConnected(kConnectTime)) {
    out << "Deskflow isn't running.\n";
    return isOff ? s_exitSuccess : s_exitFailed;
  }
  socket.write(message + '\n');

  const auto state = waitForState(socket, isOff);
  if (!state) {
    out << "Deskflow didn't answer in time.\n";
    return s_exitFailed;
  }
  out << describe(*state) << "\n";
  return s_exitSuccess;
}
