#include <cassert>

#include "igl/path/simulated_libaio.hh"

void runSimulatedLibaioTests() {
  using namespace IGL;

  SimulatedLibaio libaio;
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
}
