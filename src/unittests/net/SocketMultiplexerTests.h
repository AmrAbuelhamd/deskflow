/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "arch/Arch.h"
#include "base/Log.h"

#include <QObject>

class SocketMultiplexerTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void addSocketWakesFirstPoll();

private:
  Arch m_arch;
  Log m_log;
};
