#include <cassert>

#include "igl/path/cpu_staged_runtime_path.hh"

void runCPUStagedRuntimePathTests() {
  using namespace IGL;

  CPUStagedParams params;
  params.aioQD = 7;
  params.aioBlockSize = 4096;
  CPUStagedRuntimePath runtime(params);

  params.aioQD = 1;
  params.aioBlockSize = 1024;

  assert(runtime.pendingVisibleCount() == 0);
  assert(runtime.params().aioQD == 7);
  assert(runtime.params().aioBlockSize == 4096);
}
