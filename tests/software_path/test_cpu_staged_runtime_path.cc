#include <cassert>

#include "igl/path/cpu_staged_runtime_path.hh"

void runCPUStagedRuntimePathTests() {
  using namespace IGL;

  CPUStagedParams params;
  CPUStagedRuntimePath runtime(params);
  assert(runtime.pendingVisibleCount() == 0);
}
