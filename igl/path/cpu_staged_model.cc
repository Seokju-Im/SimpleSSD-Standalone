#include "igl/path/cpu_staged_model.hh"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <deque>
#include <stdexcept>
#include <utility>
#include <vector>

namespace IGL {

namespace {

void validateParams(const CPUStagedParams &params) {
  if (params.aioBlockSize == 0) {
    throw std::invalid_argument("aioBlockSize must be positive");
  }
  if (params.aioQD == 0) {
    throw std::invalid_argument("aioQD must be positive");
  }
  if (params.stagingCapacityBytes == 0) {
    throw std::invalid_argument("stagingCapacityBytes must be positive");
  }
  if (params.stagingServiceBWBytesPerNs <= 0.0) {
    throw std::invalid_argument("stagingServiceBWBytesPerNs must be positive");
  }
  if (params.copyBWBytesPerNs <= 0.0) {
    throw std::invalid_argument("copyBWBytesPerNs must be positive");
  }
}

uint64_t copyTimeNs(uint64_t bytes, const CPUStagedParams &params) {
  if (bytes == 0) {
    return 0;
  }
  return params.gapFixedNs +
         static_cast<uint64_t>(std::ceil(bytes / params.copyBWBytesPerNs));
}

uint64_t stageTimeNs(uint64_t bytes, const CPUStagedParams &params) {
  if (bytes == 0) {
    return 0;
  }
  return static_cast<uint64_t>(
      std::ceil(bytes / params.stagingServiceBWBytesPerNs));
}

uint64_t effectiveCapacityBytes(const CPUStagedParams &params) {
  return std::min<uint64_t>(params.stagingCapacityBytes,
                            static_cast<uint64_t>(params.aioQD) *
                                params.aioBlockSize);
}

}  // namespace

std::vector<uint64_t> splitRequest(uint64_t size, uint64_t blockSize) {
  if (blockSize == 0) {
    throw std::invalid_argument("blockSize must be positive");
  }
  if (size == 0) {
    return {};
  }

  std::vector<uint64_t> blocks;
  while (size > blockSize) {
    blocks.push_back(blockSize);
    size -= blockSize;
  }
  blocks.push_back(size);
  return blocks;
}

CPUStagedResult modelCPUStaged(uint64_t storageDoneNs,
                               uint64_t size,
                               const CPUStagedParams &params) {
  validateParams(params);

  const auto capacityBytes = effectiveCapacityBytes(params);
  uint64_t currentNs = storageDoneNs;
  uint64_t nextCopyFreeNs = storageDoneNs;
  uint64_t nextStageFreeNs = storageDoneNs;
  uint64_t completeNs = storageDoneNs;
  uint64_t freeBytes = capacityBytes;

  std::deque<std::pair<uint64_t, uint64_t>> pendingReleases;

  for (const auto blockBytes : splitRequest(size, params.aioBlockSize)) {
    if (blockBytes > capacityBytes) {
      throw std::invalid_argument("sub-block exceeds staging capacity");
    }

    while (freeBytes < blockBytes) {
      if (pendingReleases.empty()) {
        break;
      }

      currentNs = std::max(currentNs, pendingReleases.front().first);
      while (!pendingReleases.empty() &&
             pendingReleases.front().first <= currentNs) {
        freeBytes += pendingReleases.front().second;
        pendingReleases.pop_front();
      }
    }

    const uint64_t stageStartNs = std::max(nextStageFreeNs, currentNs);
    const uint64_t stageDoneNs = stageStartNs + stageTimeNs(blockBytes, params);
    nextStageFreeNs = stageDoneNs;
    freeBytes -= blockBytes;

    const uint64_t copyStartNs = std::max(nextCopyFreeNs, stageDoneNs);
    const uint64_t copyDoneNs = copyStartNs + copyTimeNs(blockBytes, params);
    nextCopyFreeNs = copyDoneNs;
    pendingReleases.push_back({copyDoneNs, blockBytes});

    currentNs = stageDoneNs;
    completeNs = copyStartNs;
  }

  return {storageDoneNs, completeNs, nextCopyFreeNs};
}

}  // namespace IGL
