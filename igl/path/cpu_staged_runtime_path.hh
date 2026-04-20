#pragma once

#include <cstddef>

#include "igl/path/cpu_staged_model.hh"

namespace IGL {

class CPUStagedRuntimePath {
 public:
  explicit CPUStagedRuntimePath(const CPUStagedParams &params) : params(params) {}

  size_t pendingVisibleCount() const { return pendingVisible; }

 private:
  CPUStagedParams params;
  size_t pendingVisible = 0;
};

}  // namespace IGL
