#include <cassert>
#include <stdexcept>

#include "igl/path/simulated_nvfs.hh"

void runSimulatedNvfsTests() {
  using namespace IGL;

  SimulatedNvfs nvfs;
  auto ctx = nvfs.driverOpen();
  auto ctxCopy = ctx;
  assert(ctx.valid());
  assert(ctxCopy.valid());
  assert(nvfs.activeContextCount() == 1);

  nvfs.registerFile(ctx, 3);
  nvfs.registerBuffer(ctx, 0x1000, 4096);

  auto submitted = nvfs.submitDirectRead(ctx, 7, 3, 0x1000, 4096, 1000);
  assert(submitted);
  assert(nvfs.outstandingCount(ctx) == 1);

  nvfs.notifyLowerCompletion(ctx, 7, 1600);
  assert(nvfs.outstandingCount(ctx) == 0);
  assert(nvfs.completedCount(ctx) == 1);

  auto done = nvfs.getCompleted(ctx, 1, 1);
  assert(done.size() == 1);
  assert(done[0].requestId == 7);
  assert(done[0].submitTick == 1000);
  assert(done[0].completeTick == 1600);

  bool threw = false;
  try {
    (void)nvfs.submitDirectRead(ctx, 8, 99, 0x1000, 4096, 2000);
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  assert(threw);

  nvfs.driverClose(ctx);
  assert(!ctx.valid());
  assert(!ctxCopy.valid());
}
