/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "CableNameTests.h"

#include "gui/core/CableName.h"

#include <QCoreApplication>
#include <QHostInfo>
#include <QSignalSpy>
#include <QTest>

using namespace deskflow::gui;

namespace {

//! An address that only this computer can look up, so the test stays off the network
CableAddress localAddress(const char *ip)
{
  return {kDNSServiceInterfaceIndexLocalOnly, QHostAddress(QString::fromLatin1(ip))};
}

QStringList lookUp(const QString &name)
{
  QStringList result;
  for (const auto &address : QHostInfo::fromName(name).addresses()) {
    result.append(address.toString());
  }
  result.sort();
  return result;
}

} // namespace

void CableNameTests::nameFromHostName()
{
  QCOMPARE(CableName::fromHostName(QStringLiteral("MyMac")), QStringLiteral("MyMac-cable.local"));
  QCOMPARE(CableName::fromHostName(QString()), QString());

  // macOS puts these numbers behind the name after a clash, the others are part of it
  QCOMPARE(CableName::fromHostName(QStringLiteral("MyMac-2")), QStringLiteral("MyMac-cable.local"));
  QCOMPARE(CableName::fromHostName(QStringLiteral("MyMac-12")), QStringLiteral("MyMac-cable.local"));
  QCOMPARE(CableName::fromHostName(QStringLiteral("MyMac-1")), QStringLiteral("MyMac-1-cable.local"));
  QCOMPARE(CableName::fromHostName(QStringLiteral("MyMac-2026")), QStringLiteral("MyMac-2026-cable.local"));

  // the part before ".local" can have up to 63 characters
  const auto longest = CableName::fromHostName(QString(63, QLatin1Char('a')));
  QCOMPARE(longest, QString(57, QLatin1Char('a')) + QStringLiteral("-cable.local"));
}

void CableNameTests::announcesAndFollowsChanges()
{
  const auto name = CableName::fromHostName(QStringLiteral("test%1").arg(QCoreApplication::applicationPid()));
  const auto first = localAddress("192.0.2.1");
  const auto second = localAddress("192.0.2.2");
  const auto ipv6 = localAddress("2001:db8::1");

  CableName cable;
  const QSignalSpy changes(&cable, &CableName::nameChanged);
  QCOMPARE(cable.name(), QString());

  cable.announce(name, {first, ipv6});
  if (!QTest::qWaitFor([&cable] { return !cable.name().isEmpty(); }))
    QSKIP("this computer doesn't let the test announce a name");
  QCOMPARE(cable.name(), name);
  QTRY_COMPARE(lookUp(name), QStringList({QStringLiteral("192.0.2.1"), QStringLiteral("2001:db8::1")}));

  // an address changed
  cable.announce(name, {second, ipv6});
  QTRY_COMPARE(lookUp(name), QStringList({QStringLiteral("192.0.2.2"), QStringLiteral("2001:db8::1")}));
  QCOMPARE(cable.name(), name);
  QCOMPARE(changes.count(), 1);

  // the cable is out, then back
  cable.announce(name, {});
  QCOMPARE(cable.name(), QString());
  cable.announce(name, {second, ipv6});
  QCOMPARE(cable.name(), name);
  QCOMPARE(changes.count(), 3);

  // the computer got another name, and then another address before the first one was announced
  const auto newName = CableName::fromHostName(QStringLiteral("renamed%1").arg(QCoreApplication::applicationPid()));
  cable.announce(newName, {first, ipv6});
  cable.announce(newName, {second, ipv6});
  QTRY_COMPARE(cable.name(), newName);
  QTRY_COMPARE(lookUp(newName), QStringList({QStringLiteral("192.0.2.2"), QStringLiteral("2001:db8::1")}));

  cable.stop();
  QCOMPARE(cable.name(), QString());
}

QTEST_MAIN(CableNameTests)
