#include <cassert>

#include "igl/path/simulated_libaio.hh"

void runSimulatedLibaioTests() {
  using namespace IGL;

  CPUStagedParams params;
  params.aioQD = 2;
  params.aioBlockSize = 256;
  params.stagingCapacityBytes = 512;
  params.stagingServiceBWBytesPerNs = 10.0;
  params.copyBWBytesPerNs = 1.0;
  params.gapFixedNs = 10;

  SimulatedLibaio libaio(params);
  assert(libaio.activeContextCount() == 0);

  auto ctx = libaio.ioSetup(16);
  auto ctxCopy = ctx;

  assert(ctx.valid());
  assert(ctxCopy.valid());
  assert(libaio.activeContextCount() == 1);

  libaio.ioDestroy(ctx);

  assert(!ctx.valid());
  assert(!ctxCopy.valid());
  assert(libaio.activeContextCount() == 0);

  libaio.ioDestroy(ctx);
  assert(!ctx.valid());
  assert(libaio.activeContextCount() == 0);

  auto ioCtx = libaio.ioSetup(8);
  libaio.submitRead(ioCtx, 7, 700, 1000);
  assert(libaio.outstandingCount(ioCtx) == 1);
  assert(libaio.completedCount(ioCtx) == 0);

  libaio.notifyLowerCompletion(ioCtx, 7, 1300);
  assert(libaio.outstandingCount(ioCtx) == 0);
  assert(libaio.completedCount(ioCtx) == 1);

  auto done = libaio.wait(ioCtx);
  assert(done.ready);
  assert(done.requestId == 7);
  assert(done.visibleTick > 1300);
  assert(libaio.completedCount(ioCtx) == 0);

  libaio.ioDestroy(ioCtx);
  assert(!ioCtx.valid());
}
