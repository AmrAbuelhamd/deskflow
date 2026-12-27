/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/Clipboard.h"
#include "server/BaseClientProxy.h"

#include <QSize>

#include <functional>

class IEventQueue;

namespace deskflow::phone {
class PhoneLink;
}

//! The phone plugged into this computer, as a client that needs no connection of its own
class PhoneClientProxy : public BaseClientProxy
{
public:
  //! \p seqNum gives the number that clipboard events have to carry
  PhoneClientProxy(
      deskflow::phone::PhoneLink &link, QSize screen, std::function<uint32_t()> seqNum, IEventQueue *events
  );
  PhoneClientProxy(PhoneClientProxy const &) = delete;
  PhoneClientProxy(PhoneClientProxy &&) = delete;
  ~PhoneClientProxy() override;

  PhoneClientProxy &operator=(PhoneClientProxy const &) = delete;
  PhoneClientProxy &operator=(PhoneClientProxy &&) = delete;

  // IComputer
  void *getEventTarget() const override;
  bool getClipboard(ClipboardID id, IClipboard *clipboard) const override;
  void getShape(int32_t &x, int32_t &y, int32_t &width, int32_t &height) const override;
  void getCursorPos(int32_t &x, int32_t &y) const override;

  // IClient
  void enter(int32_t xAbs, int32_t yAbs, uint32_t seqNum, KeyModifierMask mask, bool forScreensaver) override;
  bool leave() override;
  void setClipboard(ClipboardID id, const IClipboard *clipboard) override;
  void grabClipboard(ClipboardID id) override;
  void setClipboardDirty(ClipboardID id, bool dirty) override;
  void keyDown(KeyID id, KeyModifierMask mask, KeyButton button, const std::string &language) override;
  void keyRepeat(KeyID id, KeyModifierMask mask, int32_t count, KeyButton button, const std::string &language) override;
  void keyUp(KeyID id, KeyModifierMask mask, KeyButton button) override;
  void mouseDown(ButtonID id) override;
  void mouseUp(ButtonID id) override;
  void mouseMove(int32_t xAbs, int32_t yAbs) override;
  void mouseRelativeMove(int32_t xRel, int32_t yRel) override;
  void mouseWheel(int32_t xDelta, int32_t yDelta) override;

  // BaseClientProxy
  void close(const char *msg) const override;

  // the phone has no use for these
  void screensaver(bool) override
  {
  }
  void resetOptions() override
  {
  }
  void setOptions(const OptionsList &) override
  {
  }
  void sendDragInfo(uint32_t, const char *, size_t) override
  {
  }
  void fileChunkSending(uint8_t, char *, size_t) override
  {
  }
  std::string getSecureInputApp() const override
  {
    return "";
  }
  void secureInputNotification(const std::string &) const override
  {
  }
  deskflow::IStream *getStream() const override
  {
    return nullptr;
  }

private:
  void moveTo(int32_t x, int32_t y);
  double xFraction() const;
  double yFraction() const;
  void turned(QSize screen);
  void copied(const std::string &text);

  deskflow::phone::PhoneLink &m_link;
  std::function<uint32_t()> m_seqNum;
  IEventQueue *m_events;
  QSize m_screen;
  int32_t m_x = 0;
  int32_t m_y = 0;
  Clipboard m_clipboard;
  bool m_clipboardDirty = true;
};
