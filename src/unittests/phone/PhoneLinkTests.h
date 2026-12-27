/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "arch/Arch.h"
#include "base/Log.h"

#include <QTemporaryDir>
#include <QTest>

class PhoneLinkTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void init();
  // Test are run in order top to bottom
  void sendsAndReceives();
  void keepsDeskflowsPortFromAdb();
  void comesBackAfterTheCableWasOut();
  void leavesThePhoneAloneForAWhile();
  void switchesOnAndOff();
  void saysTheSameErrorOnce();

private:
  QByteArray phoneFile(const char *name) const;

  Arch m_arch;
  Log m_log;
  std::unique_ptr<QTemporaryDir> m_sdk;
};
