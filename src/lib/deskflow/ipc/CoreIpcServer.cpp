/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025-2026 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "CoreIpcServer.h"

#include "base/Log.h"
#include "common/Constants.h"
#include "phone/PhoneLink.h"
#include "sharedmonitor/SharedMonitor.h"

#include <QLocalSocket>

namespace deskflow::core::ipc {

static CoreIpcServer *s_instance = nullptr;

CoreIpcServer::CoreIpcServer(QObject *parent) : IpcServer(parent, kCoreIpcName, QStringLiteral("core"))
{
  assert(s_instance == nullptr);
  s_instance = this;
}

CoreIpcServer &CoreIpcServer::instance()
{
  assert(s_instance != nullptr);
  return *s_instance;
}

void CoreIpcServer::processCommand(QLocalSocket *clientSocket, const QString &command, const QStringList &parts)
{
  if (command == QStringLiteral("stop")) {
    LOG_DEBUG("core ipc server got stop message");
    writeToClientSocket(clientSocket, QStringLiteral("ok"));
    broadcastCommand(QStringLiteral("bye"));
    Q_EMIT stopProcessRequested();
    return;
  }
  if (command == QStringLiteral("sharedMonitorQuery")) {
    const auto state = QString::fromStdString(deskflow::sharedmonitor::state());
    writeToClientSocket(clientSocket, QStringLiteral("sharedMonitor=%1").arg(state));
    return;
  }
  if (command == QStringLiteral("sharedMonitorSwitch")) {
    // "here": show this computer on the monitor, "other": the other computer
    deskflow::sharedmonitor::requestSwitch(parts.size() >= 2 && parts.at(1) == QStringLiteral("here"));
    return;
  }
  if (command.startsWith(QStringLiteral("phone"))) {
    processPhoneCommand(clientSocket, command, parts.value(1));
    return;
  }
  LOG_WARN("core ipc server got unknown command: %s", command.toUtf8().constData());
}

void CoreIpcServer::processPhoneCommand(QLocalSocket *clientSocket, const QString &command, const QString &args)
{
  auto *phone = deskflow::phone::PhoneLink::instance();
  if (phone == nullptr) {
    writeToClientSocket(clientSocket, QStringLiteral("phone=None"));
    return;
  }

  if (command == QStringLiteral("phoneSwitch")) {
    phone->switchOn(args == QStringLiteral("on"));
  } else if (command == QStringLiteral("phonePause")) {
    phone->pause(std::chrono::minutes(args.toInt()));
  } else if (command == QStringLiteral("phoneResume")) {
    phone->resume();
  }
  phone->reportState(); // the answer to any of these
}

} // namespace deskflow::core::ipc
