/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

//! "deskflow-core phone ..." asks the running Deskflow to leave the phone alone for a while, e.g.
//! before testing an app on it. Returns the exit code.
int runPhoneCommand(int argc, char **argv);
