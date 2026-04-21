#include <cassert>
#include <functional>
#include <vector>
#include <stdexcept>

#include "igl/path/simulated_nvfs.hh"

namespace {

class FakeLowerSubmitter {
 public:
  struct Emitted {
    uint64_t requestId;
    uint64_t offset;
    uint64_t size;
    std::function<void(uint64_t, uint64_t)> callback;
  };

  std::vector<Emitted> emitted;

  void operator()(const IGL::SimulatedNvfs::LowerReadRequest &request) {
    emitted.push_back(Emitted{request.requestId, request.fileOffset,
                              request.size, request.callback});
  }
};

class ThrowingLowerSubmitter {
 public:
  void operator()(const IGL::SimulatedNvfs::LowerReadRequest &) {
    throw std::runtime_error("lower submit failed");
  }
};

template <typename Fn>
void expectInvalidArgument(Fn &&fn) {
  bool threw = false;
  try {
    fn();
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  assert(threw);
}

}  // namespace

void runSimulatedNvfsTests() {
  using namespace IGL;

  SimulatedNvfs nvfs;
  assert(nvfs.activeContextCount() == 0);

  auto ctx = nvfs.driverOpen();
  auto ctxCopy = ctx;
  assert(ctx.valid());
  assert(ctxCopy.valid());
  assert(nvfs.activeContextCount() == 1);

  nvfs.registerFile(ctx, 3);
  nvfs.registerBuffer(ctx, 0x1000, 4096);
  expectInvalidArgument([&] {
    nvfs.registerBuffer(ctx, 0x1000, 4096);
  });
  expectInvalidArgument([&] {
    nvfs.registerBuffer(ctx, 0x2000, 0);
  });

  FakeLowerSubmitter lower;
  const bool submitted =
      nvfs.submitDirectRead(ctx, 7, 3, 0x1800, 1024, 0, 1000, std::ref(lower));
  assert(submitted);
  assert(lower.emitted.size() == 1);
  assert(lower.emitted[0].requestId == 7);
  assert(lower.emitted[0].offset == 0);
  assert(lower.emitted[0].size == 1024);
  assert(nvfs.outstandingCount(ctx) == 1);

  expectInvalidArgument([&] {
    (void)nvfs.submitDirectRead(ctx, 7, 3, 0x1800, 1024, 1010);
  });

  expectInvalidArgument([&] {
    (void)nvfs.submitDirectRead(ctx, 8, 3, 0x1800, 3200, 1020);
  });

  ThrowingLowerSubmitter throwingLower;
  const size_t outstandingBeforeThrow = nvfs.outstandingCount(ctx);
  bool threw = false;
  try {
    (void)nvfs.submitDirectRead(ctx, 12, 3, 0x1000, 256, 0, 2200,
                                std::ref(throwingLower));
  } catch (const std::runtime_error &) {
    threw = true;
  }
  assert(threw);
  assert(nvfs.outstandingCount(ctx) == outstandingBeforeThrow);
  assert(nvfs.submitDirectRead(ctx, 12, 3, 0x1000, 256, 0, 2300,
                               std::ref(lower)));
  assert(nvfs.outstandingCount(ctx) == outstandingBeforeThrow + 1);
  lower.emitted.back().callback(12, 2800);
  auto recovered = nvfs.getCompleted(ctx, 1, 1);
  assert(recovered.size() == 1);
  assert(recovered[0].requestId == 12);

  expectInvalidArgument([&] {
    nvfs.notifyLowerCompletion(ctx, 99, 1100);
  });

  lower.emitted[0].callback(7, 1600);
  assert(nvfs.outstandingCount(ctx) == 0);
  assert(nvfs.completedCount(ctx) == 1);

  auto gated = nvfs.getCompleted(ctx, 2, 1);
  assert(gated.empty());
  assert(nvfs.completedCount(ctx) == 1);

  auto done = nvfs.getCompleted(ctx, 1, 1);
  assert(done.size() == 1);
  assert(done[0].requestId == 7);
  assert(done[0].submitTick == 1000);
  assert(done[0].completeTick == 1600);
  assert(nvfs.completedCount(ctx) == 0);

  expectInvalidArgument([&] {
    (void)nvfs.submitDirectRead(ctx, 9, 99, 0x1800, 1024, 2000);
  });

  nvfs.submitDirectRead(ctx, 10, 3, 0x1000, 512, 0, 2100, std::ref(lower));
  lower.emitted.back().callback(10, 2600);
  auto second = nvfs.getCompleted(ctx, 1, 1);
  assert(second.size() == 1);
  assert(second[0].requestId == 10);

  nvfs.driverClose(ctx);
  assert(!ctx.valid());
  assert(!ctxCopy.valid());
  assert(nvfs.activeContextCount() == 0);

  expectInvalidArgument([&] { nvfs.registerFile(ctx, 4); });
  expectInvalidArgument([&] {
    (void)nvfs.submitDirectRead(ctx, 11, 3, 0x1000, 256, 3000);
  });
  expectInvalidArgument([&] {
    (void)nvfs.notifyLowerCompletion(ctx, 10, 3200);
  });
  expectInvalidArgument([&] { (void)nvfs.getCompleted(ctx, 1, 1); });
}
