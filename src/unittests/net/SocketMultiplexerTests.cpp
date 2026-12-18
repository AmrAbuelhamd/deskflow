/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Amr Mohamed
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "SocketMultiplexerTests.h"

#include "net/ISocket.h"
#include "net/ISocketMultiplexerJob.h"
#include "net/SocketMultiplexer.h"

#include <QTest>

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

namespace {

using namespace std::chrono_literals;

// Only a key for the multiplexer's job list
class StubSocket : public ISocket
{
public:
  void bind(const NetworkAddress &) override
  {
    // not used
  }

  void close() override
  {
    // not used
  }

  void *getEventTarget() const override
  {
    return nullptr;
  }
};

// Waits for its socket to become readable. If given a flag, it stalls the first time the
// service thread asks, which it does while it holds the job list just before its first poll.
class ReadJob : public ISocketMultiplexerJob
{
public:
  explicit ReadJob(ArchSocket socket, std::atomic<bool> *asked = nullptr) : m_socket(socket), m_asked(asked)
  {
    // nothing else to set up
  }

  ISocketMultiplexerJob *run(bool, bool, bool) override
  {
    return this;
  }

  ArchSocket getSocket() const override
  {
    return m_socket;
  }

  bool isReadable() const override
  {
    if (m_asked != nullptr && !m_asked->exchange(true)) {
      std::this_thread::sleep_for(100ms); // time for the test to add its second socket
    }
    return true;
  }

  bool isWritable() const override
  {
    return false;
  }

private:
  ArchSocket m_socket;
  std::atomic<bool> *m_asked;
};

// A listening socket nobody connects to, so it never becomes readable, or null
ArchSocket idleSocket()
{
  auto addresses = ARCH->nameToAddr("127.0.0.1");
  if (addresses.empty()) {
    return nullptr;
  }

  ArchSocket socket = ARCH->newSocket(IArchNetwork::AddressFamily::INet, IArchNetwork::SocketType::Stream);
  ARCH->setAddrPort(addresses.front(), 0); // any free port
  ARCH->bindSocket(socket, addresses.front());
  ARCH->listenOnSocket(socket);
  for (auto address : addresses) {
    ARCH->closeAddr(address);
  }
  return socket;
}

// Adds a second socket while the multiplexer's service thread holds the job list for its first poll
void addSocketDuringFirstPoll(ArchSocket idle)
{
  std::atomic<bool> asked = false;
  StubSocket first;
  StubSocket second;
  SocketMultiplexer multiplexer;
  multiplexer.addSocket(&first, new ReadJob(idle, &asked));
  while (!asked) {
    std::this_thread::yield();
  }
  multiplexer.addSocket(&second, new ReadJob(idle));
}

} // namespace

void SocketMultiplexerTests::initTestCase()
{
  m_arch.init();
}

// What hung TCPSocketTests on Windows CI: the multiplexer's service thread holds the job list
// while it polls, so a socket added after it took the list has to wake its first poll, or
// addSocket() waits for the list forever
void SocketMultiplexerTests::addSocketWakesFirstPoll()
{
  ArchSocket idle = idleSocket();
  QVERIFY(idle != nullptr);

  auto done = std::make_shared<std::atomic<bool>>(false);
  std::thread adder([idle, done] {
    addSocketDuringFirstPoll(idle);
    *done = true;
  });

  const auto deadline = std::chrono::steady_clock::now() + 10s;
  while (!*done && std::chrono::steady_clock::now() < deadline) {
    std::this_thread::sleep_for(10ms);
  }
  if (!*done) {
    adder.detach(); // it can't be woken, so leave it to the end of the process
    QFAIL("addSocket() waited forever for the multiplexer's first poll");
  }
  adder.join();
  ARCH->closeSocket(idle);
}

QTEST_MAIN(SocketMultiplexerTests)
