/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include <QObject>

class CableNameTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void nameFromHostName();
  void announcesAndFollowsChanges();
};
