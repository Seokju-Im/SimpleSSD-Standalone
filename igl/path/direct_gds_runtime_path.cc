#include "igl/path/direct_gds_runtime_path.hh"

#include <stdexcept>

namespace IGL {

DirectGdsRuntimePath::DirectGdsRuntimePath(const DirectGdsRuntimeParams &p)
    : params(p) {}

DirectGdsRuntimePath::CompletionResult DirectGdsRuntimePath::onKernelCompletion(
    uint64_t requestId, uint64_t completeTick) {
  if (params.directTailNs > (1ULL << 60)) {
    throw std::invalid_argument("direct tail out of range");
  }

  return CompletionResult{requestId, completeTick,
                          completeTick + params.directTailNs};
}

size_t DirectGdsRuntimePath::pendingVisibleCount() const {
  return 0;
}

}  // namespace IGL
