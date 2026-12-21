/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QString>

#include <string>
#include <vector>

class QNetworkInterface;

namespace deskflow::net {

enum class AdapterKind
{
  Other,
  Ethernet,
  WiFi
};

//! An adapter of this computer that has an IPv6 link-local address
struct LinkLocalAdapter
{
  unsigned int scopeId = 0;
  AdapterKind kind = AdapterKind::Other;

  bool operator==(const LinkLocalAdapter &other) const = default;
};

//! Whether an adapter's name belongs to a virtual one: VM bridges, containers, tunnels and VPNs
bool isVirtualAdapterName(const QString &name);

//! Whether an adapter is virtual: by its name, by being point-to-point, or by its type
bool isVirtualAdapter(const QNetworkInterface &adapter);

//! The adapter's kind from its type
AdapterKind adapterKind(const QNetworkInterface &adapter);

//! Whether host is an IPv6 link-local address that doesn't say which adapter to use, e.g. fe80::1
bool isUnscopedLinkLocal(const std::string &host);

//! This computer's adapters that are up, physical and have an IPv6 link-local address
std::vector<LinkLocalAdapter> linkLocalAdapters();

//! Scope ids to try for an unscoped link-local address, best first: Ethernet, Wi-Fi, then the rest
std::vector<unsigned int> linkLocalScopes(std::vector<LinkLocalAdapter> adapters);

} // namespace deskflow::net
