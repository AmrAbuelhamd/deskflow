/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "net/NetworkAdapters.h"

#include <QHostAddress>
#include <QNetworkInterface>
#include <QRegularExpression>

#include <algorithm>

namespace deskflow::net {

bool isVirtualAdapterName(const QString &name)
{
  static const auto virtualRegEx = QRegularExpression(
      QStringLiteral("^vboxnet|vmnet|docker|virbr|veth|br\\-|tun|utun|awdl|p2p|llw|anpi|tap|vEth"),
      QRegularExpression::CaseInsensitiveOption
  );
  return virtualRegEx.match(name).hasMatch();
}

bool isVirtualAdapter(const QNetworkInterface &adapter)
{
  return isVirtualAdapterName(adapter.humanReadableName()) || (adapter.flags() & QNetworkInterface::IsPointToPoint) ||
         adapter.type() == QNetworkInterface::Virtual;
}

AdapterKind adapterKind(const QNetworkInterface &adapter)
{
  switch (adapter.type()) {
  case QNetworkInterface::Ethernet:
    return AdapterKind::Ethernet;
  case QNetworkInterface::Wifi:
    return AdapterKind::WiFi;
  default:
    return AdapterKind::Other;
  }
}

bool isUnscopedLinkLocal(const std::string &host)
{
  if (host.find('%') != std::string::npos) {
    return false;
  }
  QHostAddress address;
  return address.setAddress(QString::fromStdString(host)) && address.protocol() == QHostAddress::IPv6Protocol &&
         address.isLinkLocal();
}

std::vector<LinkLocalAdapter> linkLocalAdapters()
{
  std::vector<LinkLocalAdapter> result;
  for (const auto &adapter : QNetworkInterface::allInterfaces()) {
    const auto flags = adapter.flags();
    if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning) ||
        (flags & QNetworkInterface::IsLoopBack) || isVirtualAdapter(adapter) || adapter.index() <= 0) {
      continue;
    }

    const auto entries = adapter.addressEntries();
    const bool hasLinkLocal = std::ranges::any_of(entries, [](const QNetworkAddressEntry &entry) {
      return entry.ip().protocol() == QHostAddress::IPv6Protocol && entry.ip().isLinkLocal();
    });
    if (hasLinkLocal) {
      result.push_back({static_cast<unsigned int>(adapter.index()), adapterKind(adapter)});
    }
  }
  return result;
}

std::vector<unsigned int> linkLocalScopes(std::vector<LinkLocalAdapter> adapters)
{
  // a cable is the likeliest way to the other computer, then Wi-Fi
  const auto rank = [](AdapterKind kind) {
    switch (kind) {
    case AdapterKind::Ethernet:
      return 0;
    case AdapterKind::WiFi:
      return 1;
    default:
      return 2;
    }
  };
  std::ranges::stable_sort(adapters, [&rank](const LinkLocalAdapter &a, const LinkLocalAdapter &b) {
    return rank(a.kind) < rank(b.kind);
  });

  std::vector<unsigned int> scopes;
  for (const auto &adapter : adapters) {
    if (std::ranges::find(scopes, adapter.scopeId) == scopes.end()) {
      scopes.push_back(adapter.scopeId);
    }
  }
  return scopes;
}

} // namespace deskflow::net
