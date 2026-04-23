#pragma once

#include <cstdint>
#include <functional>

namespace IGL {

enum class PathClass : uint8_t {
  CpuStagedAio = 0,
  DirectGds = 1,
};

struct PathVisibilityResult {
  PathVisibilityResult() = default;
  PathVisibilityResult(uint64_t requestId,
                       PathClass pathClass,
                       uint64_t storageDoneTick,
                       uint64_t gpuArrivedTick,
                       uint64_t visibleTick)
      : requestId(requestId),
        pathClass(pathClass),
        storageDoneTick(storageDoneTick),
        gpuArrivedTick(gpuArrivedTick),
        visibleTick(visibleTick) {}

  uint64_t requestId = 0;
  PathClass pathClass = PathClass::CpuStagedAio;
  uint64_t storageDoneTick = 0;
  uint64_t gpuArrivedTick = 0;
  uint64_t visibleTick = 0;
};

using PathVisibilitySink = std::function<void(const PathVisibilityResult &)>;

}  // namespace IGL
