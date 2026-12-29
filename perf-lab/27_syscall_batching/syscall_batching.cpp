// Send 64-byte messages to a file descriptor.
// perf: branches
#include "../common/lab.hpp"

struct Msg {
  uint64_t seq;
  char body[56];
};
static constexpr uint64_t kBatch = 64;

static int sink() {
  static const int fd = open("/dev/null", O_WRONLY);
  return fd;
}

// slow: one system call per message. /dev/null does no work at all, so this is
// the pure price of entering and leaving the kernel.
NOINLINE uint64_t one_write_each(uint64_t ops) {
  uint64_t sent = 0;
  Msg m{};
  for (uint64_t i = 0; i < ops; ++i) {
    m.seq = i;
    sent += uint64_t(write(sink(), &m, sizeof m));
  }
  return sent;
}

// fast: fill a buffer, one system call per 64 messages.
NOINLINE uint64_t batched(uint64_t ops) {
  static Msg buf[kBatch];
  uint64_t sent = 0;
  for (uint64_t i = 0; i < ops; i += kBatch) {
    for (uint64_t k = 0; k < kBatch; ++k) buf[k].seq = i + k;
    sent += uint64_t(write(sink(), buf, sizeof buf));
  }
  return sent;
}

int main(int argc, char** argv) {
  return lab::run(argc, argv, "message", kBatch, {{"slow", one_write_each}, {"fast", batched}});
}
