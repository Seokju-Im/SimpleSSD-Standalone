#pragma once

#include <cstddef>
#include <cstdint>

namespace IGL {

struct DirectGdsRuntimeParams {
  uint64_t directTailNs = 500;
};

class DirectGdsRuntimePath {
 public:
  struct CompletionResult {
    uint64_t requestId;
    uint64_t completeTick;
    uint64_t visibleTick;
  };

  explicit DirectGdsRuntimePath(const DirectGdsRuntimeParams &);

  CompletionResult onKernelCompletion(uint64_t requestId, uint64_t completeTick);
  size_t pendingVisibleCount() const;

 private:
  DirectGdsRuntimeParams params;
};

}  // namespace IGL
