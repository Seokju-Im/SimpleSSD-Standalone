#pragma once

#include <cstdint>
#include <vector>

namespace IGL {

struct CPUStagedParams {
  uint64_t aioBlockSize = 256 * 1024;
  uint32_t aioQD = 2;
  uint64_t stagingCapacityBytes = 4 * 1024 * 1024;
  double stagingServiceBWBytesPerNs = 10000.0;
  double copyBWBytesPerNs = 10000.0;
  uint64_t gapFixedNs = 50000;
};

struct CPUStagedResult {
  uint64_t submitNs;
  uint64_t completeNs;
  uint64_t visibleNs;
};

std::vector<uint64_t> splitRequest(uint64_t size, uint64_t blockSize);
CPUStagedResult modelCPUStaged(uint64_t storageDoneNs,
                               uint64_t size,
                               const CPUStagedParams &params);

}  // namespace IGL
