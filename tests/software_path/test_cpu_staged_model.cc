#include <cassert>
#include <stdexcept>

#include "igl/path/cpu_staged_model.hh"

void runCPUSTagedModelTests() {
  using namespace IGL;

  CPUStagedParams params;
  assert(params.aioBlockSize > 0);
  assert(params.aioQD > 0);
  assert(params.stagingCapacityBytes > 0);

  auto blocks = splitRequest(700, 256);
  assert(blocks.size() == 3);
  assert(blocks[0] == 256);
  assert(blocks[1] == 256);
  assert(blocks[2] == 188);

  auto empty = splitRequest(0, 256);
  assert(empty.empty());

  bool threw = false;
  try {
    splitRequest(1, 0);
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  assert(threw);

  CPUStagedParams exact;
  exact.aioBlockSize = 256;
  exact.aioQD = 2;
  exact.stagingCapacityBytes = 512;
  exact.stagingServiceBWBytesPerNs = 10.0;
  exact.copyBWBytesPerNs = 1.0;
  exact.gapFixedNs = 10;

  auto result = modelCPUStaged(1000, 700, exact);
  assert(result.submitNs == 1000);
  assert(result.completeNs == 1558);
  assert(result.visibleNs == 1756);
  assert(result.completeNs >= result.submitNs);
  assert(result.visibleNs >= result.completeNs);

  CPUStagedParams constrained = exact;
  constrained.aioQD = 4;
  constrained.stagingCapacityBytes = 256;

  auto base = modelCPUStaged(1000, 700, exact);
  auto blocked = modelCPUStaged(1000, 700, constrained);

  assert(base.completeNs == 1558);
  assert(base.visibleNs == 1756);
  assert(blocked.completeNs == 1603);
  assert(blocked.visibleNs == 1801);
  assert(blocked.visibleNs > base.visibleNs);

  bool oversizedThrew = false;
  try {
    CPUStagedParams oversized = constrained;
    oversized.aioBlockSize = 300;
    oversized.aioQD = 1;
    oversized.stagingCapacityBytes = 256;
    modelCPUStaged(1000, 300, oversized);
  } catch (const std::invalid_argument &) {
    oversizedThrew = true;
  }
  assert(oversizedThrew);
}
