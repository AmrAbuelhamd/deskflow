/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QDeadlineTimer>
#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QString>

#include <dns_sd.h>

#include <vector>

class QSocketNotifier;
class QTimer;

namespace deskflow::gui {

/**
 * @brief An address of this computer on a network cable
 */
struct CableAddress
{
  uint32_t adapter = 0; ///< Index of the wired adapter that has it
  QHostAddress ip;

  bool operator==(const CableAddress &other) const = default;
};

/**
 * @brief Gives this Mac a second name on the network that only leads to its cable
 *
 * A Mac answers to its own name, e.g. "MyMac.local", on every adapter. With the cable and Wi-Fi on the same network,
 * another computer that looks the name up gets either of them. This class announces "MyMac-cable.local" on the wired
 * adapters only, each with its own addresses, and follows them when they change.
 */
class CableName : public QObject
{
  Q_OBJECT

public:
  explicit CableName(QObject *parent = nullptr);

  /**
   * @brief Takes the name off the network
   */
  ~CableName() override;

  /**
   * @brief Announce the name, and check every few seconds that it's still right
   */
  void start();

  /**
   * @brief Take the name off the network
   */
  void stop();

  /**
   * @brief Announce a name with these addresses, in place of what was announced before
   * @param name Full name, e.g. "MyMac-cable.local"
   * @param addresses The addresses it leads to, each only on its own adapter. With none, the cable is out: the name is
   * kept but nothing answers to it, so it's there again as soon as the adapter is, e.g. after a sleep.
   */
  void announce(const QString &name, const QList<CableAddress> &addresses);

  /**
   * @brief The announced name, or an empty string while other computers can't use it
   */
  QString name() const;

  /**
   * @brief The name to announce for a computer
   *
   * When another device has the Mac's own name, macOS puts a number behind it and counts it up at every clash: "MyMac",
   * "MyMac-2", "MyMac-3". That number is left out, so that the name others use stays the same.
   *
   * @param hostName The computer's own name without ".local", e.g. "MyMac"
   */
  static QString fromHostName(const QString &hostName);

Q_SIGNALS:
  /**
   * @brief Emitted when name() changes
   */
  void nameChanged(const QString &name);

private:
  struct Record
  {
    CableAddress address;
    DNSRecordRef ref = nullptr;
  };

  /**
   * @brief Announce the name of this computer as it is now
   */
  void update();

  DNSServiceErrorType open();
  void close();
  DNSServiceErrorType add(const CableAddress &address);

  /**
   * @brief Announce the next address that isn't yet, unless macOS still has to answer the one before
   *
   * While macOS asks the user whether the app may use the local network, the records wait. As far as its published
   * source shows, it can only tell one waiting record per connection apart: with more, an old address might stay later.
   */
  DNSServiceErrorType addNext();

  void readReplies();
  void fail(DNSServiceErrorType error);
  void reportName();

  static void DNSSD_API
  handleReply(DNSServiceRef service, DNSRecordRef ref, DNSServiceFlags flags, DNSServiceErrorType error, void *context);

  QTimer *m_checkTimer = nullptr;
  QString m_name;
  QString m_reportedName;
  bool m_isCableOut = true;
  QList<CableAddress> m_addresses;   ///< What the name should lead to
  DNSServiceRef m_service = nullptr; ///< Connection to macOS's name service; closing it takes its records away
  QSocketNotifier *m_replies = nullptr;
  std::vector<Record> m_records;
  bool m_isWaiting = false;   ///< For macOS's answer to the last record
  bool m_isAnnounced = false; ///< All addresses have been, at least the first ones
  DNSServiceErrorType m_replyError = kDNSServiceErr_NoError;
  DNSServiceErrorType m_loggedError = kDNSServiceErr_NoError;
  QDeadlineTimer m_retryAfter; ///< Has expired unless something failed
};

} // namespace deskflow::gui
