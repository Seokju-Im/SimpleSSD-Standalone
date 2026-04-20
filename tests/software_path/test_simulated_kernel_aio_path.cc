#include <cassert>

#include "igl/path/simulated_kernel_aio_path.hh"

void runSimulatedKernelAioPathTests() {
  using namespace IGL;

  SimulatedKernelAioPath::Context ctx(8);
  SimulatedKernelAioPath::Context other(2);

  assert(ctx.maxEvents() == 8);
  assert(other.maxEvents() == 2);
  assert(ctx.outstandingCount() == 0);
  assert(ctx.completedCount() == 0);
  assert(other.outstandingCount() == 0);
  assert(other.completedCount() == 0);
}
