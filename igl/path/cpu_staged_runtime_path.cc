#include "igl/path/cpu_staged_runtime_path.hh"

namespace IGL {

uint64_t CPUStagedRuntimePath::onKernelReapedCompletion(
    uint64_t kernelCompleteTick, uint64_t size) {
  pendingVisible++;
  try {
    const auto result = modelCPUStaged(kernelCompleteTick, size, storedParams);
    pendingVisible--;
    return result.visibleNs;
  } catch (...) {
    pendingVisible--;
    throw;
  }
}

}  // namespace IGL
