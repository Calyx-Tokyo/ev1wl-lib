#pragma once

#include "ev1wl/protocol.hpp"
#include "ev1wl/types.hpp"

#include <atomic>
#include <chrono>
#include <mutex>

namespace ev1wl {

struct ReceiveResult {
  Status status;
  Bytes message;
};

/// Blocking MIDI transport contract used by Session. Implementations own the
/// platform event loop and must make receive() interruptible through cancel().
/// Session serializes calls, so a transport never receives concurrent I/O.
class IMidiTransport {
 public:
  virtual ~IMidiTransport() = default;

  [[nodiscard]] virtual Status open() = 0;
  [[nodiscard]] virtual bool isOpen() const noexcept = 0;
  [[nodiscard]] virtual Status send(const Bytes& message) = 0;
  [[nodiscard]] virtual ReceiveResult receive(
      std::chrono::milliseconds timeout) = 0;
  virtual void cancel() noexcept = 0;
  virtual void close() noexcept = 0;
};

struct SessionOptions {
  std::chrono::milliseconds request_timeout{3000};
  std::size_t maximum_unrelated_messages = 128;
};

/// Fail-closed EV-1-WL configuration session. Operations are synchronous and
/// single-flight; callers that need asynchronous UI behavior run them on their
/// own worker. Every operation attempts to leave editor communication mode,
/// including error and cancellation paths.
class Session {
 public:
  explicit Session(IMidiTransport& transport, SessionOptions options = {});
  ~Session();

  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;

  [[nodiscard]] HandshakeResult handshake();
  [[nodiscard]] SnapshotResult readSnapshot();
  [[nodiscard]] WriteResult writeDiff(const ConfigValues& desired);

  void cancel() noexcept;
  void disconnect() noexcept;
  [[nodiscard]] bool busy() const noexcept;

 private:
  class Operation;

  [[nodiscard]] Status ensureOpen();
  [[nodiscard]] Status send(const Bytes& message);
  [[nodiscard]] ReceiveResult receiveMatching(std::uint32_t address,
                                              std::chrono::milliseconds timeout);
  [[nodiscard]] HandshakeResult handshakeInternal();
  [[nodiscard]] Status enterEditorMode(HandshakeInfo& info);
  [[nodiscard]] Status exitEditorMode();
  [[nodiscard]] SnapshotResult readSnapshotInEditorMode();
  [[nodiscard]] Status finalizeEditorMode(const Status& operation_status);

  IMidiTransport& transport_;
  SessionOptions options_;
  std::atomic<bool> cancelled_{false};
  std::atomic<bool> busy_{false};
  bool editor_mode_active_ = false;
};

}  // namespace ev1wl
