#include <cassert>
#include <limits>
#include <stdexcept>

#include "igl/path/direct_gds_runtime_path.hh"

void runDirectGdsRuntimePathTests() {
  using namespace IGL;

  DirectGdsRuntimeParams params;
  params.directTailNs = 500;

  DirectGdsRuntimePath runtime(params);
  assert(runtime.pendingVisibleCount() == 0);

  auto visible = runtime.onKernelCompletion(7, 10000);
  assert(visible.requestId == 7);
  assert(visible.storageDoneTick == 10000);
  assert(visible.gpuArrivedTick == 10000);
  assert(visible.completeTick == 10000);
  assert(visible.visibleTick == 10500);
  assert(runtime.pendingVisibleCount() == 0);

  bool threw = false;
  try {
    DirectGdsRuntimeParams bad;
    bad.directTailNs = DirectGdsRuntimePath::kMaxDirectTailNs + 1;
    DirectGdsRuntimePath invalid(bad);
    (void)invalid;
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  assert(threw);

  threw = false;
  try {
    DirectGdsRuntimeParams edge;
    edge.directTailNs = DirectGdsRuntimePath::kMaxDirectTailNs;
    DirectGdsRuntimePath overflow(edge);
    (void)overflow.onKernelCompletion(
        9, std::numeric_limits<uint64_t>::max() -
               DirectGdsRuntimePath::kMaxDirectTailNs + 1);
  } catch (const std::overflow_error &) {
    threw = true;
  }
  assert(threw);
}
