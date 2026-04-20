#include <cassert>

#include "igl/path/cpu_staged_runtime_path.hh"

void runCPUStagedRuntimePathTests() {
  using namespace IGL;

  CPUStagedParams params;
  params.aioQD = 2;
  params.aioBlockSize = 256;
  params.stagingCapacityBytes = 512;
  params.stagingServiceBWBytesPerNs = 10.0;
  params.copyBWBytesPerNs = 1.0;
  params.gapFixedNs = 10;

  CPUStagedRuntimePath runtime(params);

  params.aioQD = 1;
  params.aioBlockSize = 1024;

  assert(runtime.pendingVisibleCount() == 0);
  assert(runtime.params().aioQD == 2);
  assert(runtime.params().aioBlockSize == 256);
  assert(runtime.params().stagingCapacityBytes == 512);

  const auto expected = modelCPUStaged(1000, 700, runtime.params());
  const auto visibleTick = runtime.onKernelReapedCompletion(1000, 700);

  assert(visibleTick == expected.visibleNs);
  assert(runtime.pendingVisibleCount() == 0);
}
