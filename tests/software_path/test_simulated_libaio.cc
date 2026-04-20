#include <cassert>

#include "igl/path/simulated_libaio.hh"

void runSimulatedLibaioTests() {
  using namespace IGL;

  SimulatedLibaio libaio;
  auto ctx = libaio.ioSetup(16);
  assert(ctx.valid());
  libaio.ioDestroy(ctx);
}
