/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "NetworkAdaptersTests.h"

#include "net/NetworkAdapters.h"
#include "net/NetworkAddress.h"
#include "net/SocketException.h"

#include <QTest>

using namespace deskflow::net;

void NetworkAdaptersTests::initTestCase()
{
  m_arch.init();
}

void NetworkAdaptersTests::unscopedLinkLocal()
{
  QVERIFY(isUnscopedLinkLocal("fe80::1"));
  QVERIFY(isUnscopedLinkLocal("fe80::1234:5678:9abc:def0"));
  QVERIFY(isUnscopedLinkLocal("FE80::1"));
  QVERIFY(!isUnscopedLinkLocal("fe80::1%9"));
  QVERIFY(!isUnscopedLinkLocal("fe80::1%en0"));
  QVERIFY(!isUnscopedLinkLocal("2001:db8::1"));
  QVERIFY(!isUnscopedLinkLocal("::"));
  QVERIFY(!isUnscopedLinkLocal("192.168.1.2"));
  QVERIFY(!isUnscopedLinkLocal("169.254.1.2"));
  QVERIFY(!isUnscopedLinkLocal("fe80.local"));
  QVERIFY(!isUnscopedLinkLocal(""));
}

void NetworkAdaptersTests::scopesPutEthernetFirst()
{
  using enum AdapterKind;
  const std::vector<LinkLocalAdapter> adapters{{3, Other}, {12, WiFi}, {9, Ethernet}, {4, WiFi}, {7, Ethernet}};
  const std::vector<unsigned int> expected{9, 7, 12, 4, 3};
  QCOMPARE(linkLocalScopes(adapters), expected);
}

void NetworkAdaptersTests::scopesDropDuplicates()
{
  using enum AdapterKind;
  const std::vector<LinkLocalAdapter> adapters{{5, WiFi}, {5, WiFi}, {2, Ethernet}};
  const std::vector<unsigned int> expected{2, 5};
  QCOMPARE(linkLocalScopes(adapters), expected);
  QVERIFY(linkLocalScopes({}).empty());
}

void NetworkAdaptersTests::virtualAdapterNames()
{
  QVERIFY(isVirtualAdapterName(QStringLiteral("utun3")));
  QVERIFY(isVirtualAdapterName(QStringLiteral("awdl0")));
  QVERIFY(isVirtualAdapterName(QStringLiteral("vEthernet (WSL)")));
  QVERIFY(isVirtualAdapterName(QStringLiteral("docker0")));
  QVERIFY(!isVirtualAdapterName(QStringLiteral("en0")));
  QVERIFY(!isVirtualAdapterName(QStringLiteral("Ethernet")));
  QVERIFY(!isVirtualAdapterName(QStringLiteral("Wi-Fi")));
}

void NetworkAdaptersTests::linkLocalWithoutScopeParses()
{
  try {
    NetworkAddress bare("fe80::1", 24800);
    QCOMPARE(bare.getHostname(), std::string("fe80::1"));
    QCOMPARE(bare.getPort(), 24800);

    NetworkAddress bracketed("[fe80::1]:24801", 24800);
    QCOMPARE(bracketed.getHostname(), std::string("fe80::1"));
    QCOMPARE(bracketed.getPort(), 24801);

    NetworkAddress scoped("fe80::1%9", 24800);
    QCOMPARE(scoped.getHostname(), std::string("fe80::1%9"));
  } catch (const SocketAddressException &e) {
    QFAIL(e.what());
  }
}

void NetworkAdaptersTests::linkLocalWithoutScopeResolvesPerAdapter()
{
  const auto scopes = linkLocalScopes(linkLocalAdapters());
  if (scopes.empty()) {
    QSKIP("no physical adapter with an IPv6 link-local address here");
  }

  // one candidate for each adapter, tried in turn by the client
  NetworkAddress address("fe80::1", 24800);
  QCOMPARE(address.resolve(), scopes.size());
  for (size_t i = 0; i < scopes.size(); ++i) {
    address.resolve(i);
    QCOMPARE(ARCH->getAddrFamily(address.getAddress()), IArchNetwork::AddressFamily::INet6);
    QCOMPARE(ARCH->addrToString(address.getAddress()), std::string("fe80::1"));
  }
}

QTEST_MAIN(NetworkAdaptersTests)
