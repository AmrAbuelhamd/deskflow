/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/KeyTypes.h"

#include <cstdint>
#include <optional>

namespace deskflow::phone {

//! A key as Android knows it
struct PhoneKey
{
  int32_t keyCode = 0; //!< KeyEvent.KEYCODE_...; 0: whichever key types the letter
  char32_t letter = 0;
  int32_t meta = 0; //!< KeyEvent.META_...: the modifiers held with it

  bool operator==(const PhoneKey &) const = default;
};

//! The phone's key for one of this computer's. None for keys it has no use for, such as modifiers:
//! each key says which of those are held with it, so none can get stuck.
std::optional<PhoneKey> phoneKey(KeyID id, KeyModifierMask mask);

} // namespace deskflow::phone
