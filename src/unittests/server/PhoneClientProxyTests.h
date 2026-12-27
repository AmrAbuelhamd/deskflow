/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "arch/Arch.h"
#include "base/Log.h"

#include <QTest>

class PhoneClientProxyTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  // Test are run in order top to bottom
  void movesWithinTheScreen();
  void keepsThePointersPlaceWhenTurned();
  void sharesCopiedText();
  void ignoresKeysWithoutUse();
  void disconnects();

private:
  Arch m_arch;
  Log m_log;
};
