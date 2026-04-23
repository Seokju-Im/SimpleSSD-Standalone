#include "igl/path/direct_gds_runtime_path.hh"

#include <limits>
#include <stdexcept>

namespace IGL {

DirectGdsRuntimePath::DirectGdsRuntimePath(const DirectGdsRuntimeParams &p)
    : params(p) {
  if (params.directTailNs > kMaxDirectTailNs) {
    throw std::invalid_argument("direct tail out of range");
  }
}

DirectGdsRuntimePath::CompletionResult DirectGdsRuntimePath::onKernelCompletion(
    uint64_t requestId, uint64_t completeTick) {
  if (completeTick > std::numeric_limits<uint64_t>::max() -
                         params.directTailNs) {
    throw std::overflow_error("visible tick would overflow");
  }

  return CompletionResult{requestId, completeTick, completeTick, completeTick,
                          completeTick + params.directTailNs};
}

size_t DirectGdsRuntimePath::pendingVisibleCount() const {
  return 0;
}

}  // namespace IGL
