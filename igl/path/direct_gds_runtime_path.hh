#pragma once

#include <cstddef>
#include <cstdint>

namespace IGL {

struct DirectGdsRuntimeParams {
  // Upper bound for the direct tail latency we accept in the public contract.
  // The runtime path rejects larger tails at construction time.
  static constexpr uint64_t kMaxDirectTailNs = 1ULL << 60;

  uint64_t directTailNs = 500;
};

class DirectGdsRuntimePath {
 public:
  static constexpr uint64_t kMaxDirectTailNs =
      DirectGdsRuntimeParams::kMaxDirectTailNs;

  struct CompletionResult {
    CompletionResult() = default;
    CompletionResult(uint64_t requestId,
                     uint64_t storageDoneTick,
                     uint64_t gpuArrivedTick,
                     uint64_t completeTick,
                     uint64_t visibleTick)
        : requestId(requestId),
          storageDoneTick(storageDoneTick),
          gpuArrivedTick(gpuArrivedTick),
          completeTick(completeTick),
          visibleTick(visibleTick) {}

    uint64_t requestId;
    uint64_t storageDoneTick;
    uint64_t gpuArrivedTick;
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
