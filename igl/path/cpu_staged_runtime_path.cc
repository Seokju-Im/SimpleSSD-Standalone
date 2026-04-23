#include "igl/path/cpu_staged_runtime_path.hh"

namespace IGL {

CPUStagedRuntimeResult CPUStagedRuntimePath::onKernelReapedCompletion(
    uint64_t kernelCompleteTick, uint64_t size) {
  pendingVisible++;
  try {
    const auto result = modelCPUStaged(kernelCompleteTick, size, storedParams);
    pendingVisible--;
    return CPUStagedRuntimeResult{result.submitNs, result.completeNs,
                                  result.visibleNs};
  } catch (...) {
    pendingVisible--;
    throw;
  }
}

}  // namespace IGL
