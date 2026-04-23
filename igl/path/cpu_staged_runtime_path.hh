#pragma once

#include <cstddef>

#include "igl/path/cpu_staged_model.hh"

namespace IGL {

struct CPUStagedRuntimeResult {
  CPUStagedRuntimeResult() = default;
  CPUStagedRuntimeResult(uint64_t storageDoneTick,
                         uint64_t gpuArrivedTick,
                         uint64_t visibleTick)
      : storageDoneTick(storageDoneTick),
        gpuArrivedTick(gpuArrivedTick),
        visibleTick(visibleTick) {}

  uint64_t storageDoneTick = 0;
  uint64_t gpuArrivedTick = 0;
  uint64_t visibleTick = 0;
};

class CPUStagedRuntimePath {
 public:
  explicit CPUStagedRuntimePath(const CPUStagedParams &params)
      : storedParams(params) {}

  CPUStagedRuntimeResult onKernelReapedCompletion(uint64_t kernelCompleteTick,
                                                  uint64_t size);
  size_t pendingVisibleCount() const { return pendingVisible; }
  const CPUStagedParams &params() const { return storedParams; }

 private:
  CPUStagedParams storedParams;
  size_t pendingVisible = 0;
};

}  // namespace IGL
