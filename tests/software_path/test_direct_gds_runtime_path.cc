#include <cassert>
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
  assert(visible.completeTick == 10000);
  assert(visible.visibleTick == 10500);
  assert(runtime.pendingVisibleCount() == 0);

  bool threw = false;
  try {
    DirectGdsRuntimeParams bad;
    bad.directTailNs = static_cast<uint64_t>(-1);
    DirectGdsRuntimePath invalid(bad);
    (void)invalid.onKernelCompletion(9, 1234);
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  assert(threw);
}
