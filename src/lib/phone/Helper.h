/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

namespace deskflow::phone {

//! The code in helper/, built for Android; see EmbedHelper.cmake. Empty if it couldn't be built.
extern const unsigned char kHelper[];
extern const int kHelperSize;

} // namespace deskflow::phone
