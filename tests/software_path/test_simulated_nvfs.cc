#include <cassert>
#include <stdexcept>

#include "igl/path/simulated_nvfs.hh"

namespace {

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

  assert(nvfs.submitDirectRead(ctx, 7, 3, 0x1800, 1024, 1000));
  assert(nvfs.outstandingCount(ctx) == 1);

  expectInvalidArgument([&] {
    (void)nvfs.submitDirectRead(ctx, 7, 3, 0x1800, 1024, 1010);
  });

  expectInvalidArgument([&] {
    (void)nvfs.submitDirectRead(ctx, 8, 3, 0x1800, 3200, 1020);
  });

  expectInvalidArgument([&] {
    nvfs.notifyLowerCompletion(ctx, 99, 1100);
  });

  nvfs.notifyLowerCompletion(ctx, 7, 1600);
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

  nvfs.submitDirectRead(ctx, 10, 3, 0x1000, 512, 2100);
  nvfs.notifyLowerCompletion(ctx, 10, 2600);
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
