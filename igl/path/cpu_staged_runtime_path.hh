#pragma once

#include <cstddef>

#include "igl/path/cpu_staged_model.hh"

namespace IGL {

class CPUStagedRuntimePath {
 public:
  explicit CPUStagedRuntimePath(const CPUStagedParams &params)
      : storedParams(params) {}

  size_t pendingVisibleCount() const { return pendingVisible; }
  const CPUStagedParams &params() const { return storedParams; }

 private:
  CPUStagedParams storedParams;
  size_t pendingVisible = 0;
};

}  // namespace IGL
