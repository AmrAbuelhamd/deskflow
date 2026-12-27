/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "phone/PhoneKeys.h"

#include <map>

namespace deskflow::phone {

namespace {

// KeyEvent.META_...: each modifier's own bit and that of its left key
constexpr int32_t kShift = 0x41;
constexpr int32_t kAlt = 0x12;
constexpr int32_t kCtrl = 0x3000;
constexpr int32_t kMeta = 0x30000;

// Every KeyID in here is a key rather than a character
constexpr KeyID kFirstSpecialKey = 0xE000;
constexpr KeyID kLastSpecialKey = 0xEFFF;

// KeyEvent.KEYCODE_...
const std::map<KeyID, int32_t> kKeyCodes = {
    {kKeyBackSpace, 67},
    {kKeyTab, 61},
    {kKeyLeftTab, 61},
    {kKeyReturn, 66},
    {kKeyKP_Enter, 160},
    {kKeyEscape, 4}, // Back, as few apps listen to Escape
    {kKeyDelete, 112},
    {kKeyKP_Delete, 112},
    {kKeyInsert, 124},
    {kKeyKP_Insert, 124},
    {kKeyHome, 122},
    {kKeyKP_Home, 122},
    {kKeyEnd, 123},
    {kKeyKP_End, 123},
    {kKeyPageUp, 92},
    {kKeyKP_PageUp, 92},
    {kKeyPageDown, 93},
    {kKeyKP_PageDown, 93},
    {kKeyUp, 19},
    {kKeyKP_Up, 19},
    {kKeyDown, 20},
    {kKeyKP_Down, 20},
    {kKeyLeft, 21},
    {kKeyKP_Left, 21},
    {kKeyRight, 22},
    {kKeyKP_Right, 22},
    {kKeyMenu, 82},
    {kKeyPrint, 120},
    {kKeyWWWBack, 4},
    {kKeyWWWForward, 125},
    {kKeyWWWRefresh, 285},
    {kKeyWWWSearch, 84},
    {kKeyWWWHome, 3},
    {kKeyAudioMute, 164},
    {kKeyAudioDown, 25},
    {kKeyAudioUp, 24},
    {kKeyAudioNext, 87},
    {kKeyAudioPrev, 88},
    {kKeyAudioStop, 86},
    {kKeyAudioPlay, 85},
    {kKeyBrightnessDown, 220},
    {kKeyBrightnessUp, 221},
};

const std::map<KeyID, char32_t> kNumberPad = {
    {kKeyKP_Space, U' '},     {kKeyKP_Equal, U'='},    {kKeyKP_Multiply, U'*'}, {kKeyKP_Add, U'+'},
    {kKeyKP_Separator, U','}, {kKeyKP_Subtract, U'-'}, {kKeyKP_Decimal, U'.'},  {kKeyKP_Divide, U'/'},
};

int32_t metaState(KeyModifierMask mask)
{
  int32_t meta = 0;
  if ((mask & KeyModifierShift) != 0) {
    meta |= kShift;
  }
  if ((mask & KeyModifierAlt) != 0) {
    meta |= kAlt;
  }
  // Android's shortcuts are with Ctrl, and a Mac's with Command
  if ((mask & (KeyModifierControl | KeyModifierSuper)) != 0) {
    meta |= kCtrl;
  }
  if ((mask & KeyModifierMeta) != 0) {
    meta |= kMeta;
  }
  return meta;
}

} // namespace

std::optional<PhoneKey> phoneKey(KeyID id, KeyModifierMask mask)
{
  PhoneKey key;
  key.meta = metaState(mask);

  if (const auto found = kKeyCodes.find(id); found != kKeyCodes.end()) {
    key.keyCode = found->second;
    if (id == kKeyLeftTab) {
      key.meta |= kShift;
    }
  } else if (id >= kKeyF1 && id <= kKeyF12) {
    key.keyCode = 131 + static_cast<int32_t>(id - kKeyF1);
  } else if (id >= kKeyKP_0 && id <= kKeyKP_9) {
    key.letter = U'0' + (id - kKeyKP_0);
  } else if (const auto symbol = kNumberPad.find(id); symbol != kNumberPad.end()) {
    key.letter = symbol->second;
  } else if (id >= U' ' && (id < kFirstSpecialKey || id > kLastSpecialKey)) {
    key.letter = id;
  } else {
    return std::nullopt;
  }
  return key;
}

} // namespace deskflow::phone
