/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "CableName.h"

#include "net/NetworkAdapters.h"

#include <QDebug>
#include <QNetworkInterface>
#include <QRegularExpression>
#include <QSocketNotifier>
#include <QTimer>
#include <QtEndian>

#include <SystemConfiguration/SystemConfiguration.h>

#include <algorithm>

namespace deskflow::gui {

namespace {

constexpr int kCheckInterval = 3000;
constexpr int kRetryDelay = 10000;
constexpr int kMaxLabelLength = 63;   // of one part of a name, between the dots
constexpr uint32_t kTimeToLive = 120; // seconds; macOS's default lets others use an old address for over an hour

//! The name in System Settings > General > Sharing, without ".local"
QString localHostName()
{
  const auto name = SCDynamicStoreCopyLocalHostName(nullptr);
  if (!name)
    return {};
  const auto result = QString::fromCFString(name);
  CFRelease(name);
  return result;
}

QList<CableAddress> cableAddresses()
{
  // macOS makes "bridge100" and up for its own hotspot and for virtual machines; "bridge0" joins the Thunderbolt ports
  static const QRegularExpression sharingBridge(QStringLiteral("^bridge[1-9]"));

  QList<CableAddress> result;
  for (const auto &adapter : QNetworkInterface::allInterfaces()) {
    const auto flags = adapter.flags();
    if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning) || adapter.index() <= 0 ||
        deskflow::net::isVirtualAdapter(adapter) || sharingBridge.match(adapter.name()).hasMatch() ||
        deskflow::net::adapterKind(adapter) != deskflow::net::AdapterKind::Ethernet) {
      continue;
    }

    for (const auto &entry : adapter.addressEntries()) {
      auto ip = entry.ip();
      // the link-local address is enough for IPv6: the others come and go, and it works wherever the name does
      if (ip.protocol() == QHostAddress::IPv6Protocol && !ip.isLinkLocal())
        continue;
      ip.setScopeId(QString());
      result.append({static_cast<uint32_t>(adapter.index()), ip});
    }
  }
  return result;
}

} // namespace

CableName::CableName(QObject *parent) : QObject(parent), m_checkTimer(new QTimer(this))
{
  connect(m_checkTimer, &QTimer::timeout, this, &CableName::update);
}

CableName::~CableName()
{
  close();
}

void CableName::start()
{
  if (m_checkTimer->isActive())
    return;
  m_checkTimer->start(kCheckInterval);
  update();
}

void CableName::stop()
{
  m_checkTimer->stop();
  m_retryAfter = {};
  close();
  reportName();
}

QString CableName::name() const
{
  return m_isAnnounced && !m_isCableOut ? m_name : QString();
}

QString CableName::fromHostName(const QString &hostName)
{
  static const auto suffix = QStringLiteral("-cable");
  static const QRegularExpression clashNumber(QStringLiteral("-[0-9]+$"));
  const auto base = QString(hostName).remove(clashNumber);
  if (base.isEmpty())
    return {};
  return base.left(kMaxLabelLength - suffix.size()) + suffix + QStringLiteral(".local");
}

void CableName::update()
{
  announce(fromHostName(localHostName()), cableAddresses());
}

void CableName::announce(const QString &name, const QList<CableAddress> &addresses)
{
  m_isCableOut = addresses.isEmpty();
  if (name.isEmpty() || m_isCableOut || !m_retryAfter.hasExpired()) {
    reportName();
    return;
  }

  const auto isGone = [&addresses](const Record &record) { return !addresses.contains(record.address); };

  // records can only be taken back safely when macOS has answered all of them, otherwise all of them start again
  if (name != m_name || (m_isWaiting && std::ranges::any_of(m_records, isGone)))
    close();
  m_name = name;
  m_addresses = addresses;

  // only what changed is replaced, so the addresses that stay can be looked up all the time
  std::erase_if(m_records, [this, &isGone](const Record &record) {
    if (!isGone(record))
      return false;
    DNSServiceRemoveRecord(m_service, record.ref, 0);
    return true;
  });

  if (const auto error = addNext(); error != kDNSServiceErr_NoError)
    fail(error);
  reportName();
}

DNSServiceErrorType CableName::addNext()
{
  if (m_isWaiting)
    return kDNSServiceErr_NoError;

  const auto next = std::ranges::find_if(m_addresses, [this](const CableAddress &address) {
    return std::ranges::find(m_records, address, &Record::address) == m_records.end();
  });
  if (next == m_addresses.end())
    return kDNSServiceErr_NoError;

  if (!m_service) {
    if (const auto error = open(); error != kDNSServiceErr_NoError)
      return error;
  }
  return add(*next);
}

DNSServiceErrorType CableName::open()
{
  // all records of the name have to be on one connection: macOS takes the ones on another for a second computer's
  if (const auto error = DNSServiceCreateConnection(&m_service); error != kDNSServiceErr_NoError) {
    m_service = nullptr;
    return error;
  }
  m_replies = new QSocketNotifier(DNSServiceRefSockFD(m_service), QSocketNotifier::Read, this);
  connect(m_replies, &QSocketNotifier::activated, this, &CableName::readReplies);
  return kDNSServiceErr_NoError;
}

void CableName::close()
{
  m_records.clear();
  m_isWaiting = false;
  m_isAnnounced = false;
  m_replyError = kDNSServiceErr_NoError;
  if (m_replies) {
    m_replies->setEnabled(false);
    m_replies->deleteLater(); // this can be running in its signal
    m_replies = nullptr;
  }
  if (m_service) {
    DNSServiceRefDeallocate(m_service);
    m_service = nullptr;
  }
}

DNSServiceErrorType CableName::add(const CableAddress &address)
{
  const bool isIPv6 = address.ip.protocol() == QHostAddress::IPv6Protocol;
  const quint32 ipv4 = qToBigEndian(address.ip.toIPv4Address());
  const Q_IPV6ADDR ipv6 = address.ip.toIPv6Address();

  Record record{address};
  const auto error = DNSServiceRegisterRecord(
      m_service, &record.ref, kDNSServiceFlagsUnique, address.adapter, qPrintable(m_name),
      isIPv6 ? kDNSServiceType_AAAA : kDNSServiceType_A, kDNSServiceClass_IN, isIPv6 ? sizeof(ipv6) : sizeof(ipv4),
      isIPv6 ? static_cast<const void *>(&ipv6) : &ipv4, kTimeToLive, &CableName::handleReply, this
  );
  if (error == kDNSServiceErr_NoError) {
    m_records.push_back(record);
    m_isWaiting = true;
  }
  return error;
}

void CableName::readReplies()
{
  auto error = DNSServiceProcessResult(m_service);
  if (error == kDNSServiceErr_NoError)
    error = m_replyError;
  if (error == kDNSServiceErr_NoError)
    error = addNext();
  if (error != kDNSServiceErr_NoError)
    fail(error);
  else if (!m_isWaiting)
    m_isAnnounced = true;
  reportName();
}

void CableName::handleReply(DNSServiceRef, DNSRecordRef, DNSServiceFlags, DNSServiceErrorType error, void *context)
{
  auto *self = static_cast<CableName *>(context);
  self->m_isWaiting = false;
  if (error != kDNSServiceErr_NoError)
    self->m_replyError = error;
}

void CableName::fail(DNSServiceErrorType error)
{
  if (error != m_loggedError) {
    m_loggedError = error;
    QString reason = QStringLiteral("error %1").arg(error);
    if (error == kDNSServiceErr_NameConflict)
      reason = QStringLiteral("another computer has this name");
    else if (error == kDNSServiceErr_PolicyDenied)
      reason = QStringLiteral("not allowed under Local Network in macOS's privacy settings");
    qWarning().noquote() << QStringLiteral("can't announce %1 on the network cable: %2").arg(m_name, reason);
  }
  close();
  m_retryAfter.setRemainingTime(kRetryDelay);
}

void CableName::reportName()
{
  const auto current = name();
  if (current == m_reportedName)
    return;
  m_reportedName = current;
  if (!current.isEmpty()) {
    m_loggedError = kDNSServiceErr_NoError;
    qInfo().noquote() << "announced on the network cable as" << current;
  }
  Q_EMIT nameChanged(current);
}

} // namespace deskflow::gui
