#include <cassert>

#include "igl/path/simulated_kernel_aio_path.hh"

void runSimulatedKernelAioPathTests() {
  using namespace IGL;

  SimulatedKernelAioPath::Context ctx(8);
  assert(ctx.maxEvents == 8);
  assert(ctx.outstandingCount() == 0);
  assert(ctx.completedCount() == 0);
}
