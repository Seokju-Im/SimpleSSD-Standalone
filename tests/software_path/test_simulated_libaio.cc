#include <cassert>
#include <stdexcept>
#include <vector>

#include "igl/path/simulated_libaio.hh"

void runSimulatedLibaioTests() {
  using namespace IGL;

  CPUStagedParams params;
  params.aioQD = 2;
  params.aioBlockSize = 256;
  params.stagingCapacityBytes = 512;
  params.stagingServiceBWBytesPerNs = 10.0;
  params.copyBWBytesPerNs = 1.0;
  params.gapFixedNs = 10;

  SimulatedLibaio libaio(params);
  assert(libaio.activeContextCount() == 0);

  auto ctx = libaio.ioSetup(16);
  auto ctxCopy = ctx;

  assert(ctx.valid());
  assert(ctxCopy.valid());
  assert(libaio.activeContextCount() == 1);

  libaio.ioDestroy(ctx);

  assert(!ctx.valid());
  assert(!ctxCopy.valid());
  assert(libaio.activeContextCount() == 0);

  libaio.ioDestroy(ctx);
  assert(!ctx.valid());
  assert(libaio.activeContextCount() == 0);

  auto ioCtx = libaio.ioSetup(8);
  libaio.submitRead(ioCtx, 7, 700, 1000);
  assert(libaio.outstandingCount(ioCtx) == 1);
  assert(libaio.completedCount(ioCtx) == 0);

  libaio.notifyLowerCompletion(ioCtx, 7, 1300);
  assert(libaio.outstandingCount(ioCtx) == 0);
  assert(libaio.completedCount(ioCtx) == 1);

  auto done = libaio.wait(ioCtx);
  assert(done.ready);
  assert(done.requestId == 7);
  assert(done.visibleTick > 1300);
  assert(libaio.completedCount(ioCtx) == 0);

  libaio.submitRead(ioCtx, 8, 64, 1400);
  libaio.submitRead(ioCtx, 9, 96, 1500);
  libaio.notifyLowerCompletion(ioCtx, 8, 1600);
  libaio.notifyLowerCompletion(ioCtx, 9, 1700);

  auto first = libaio.wait(ioCtx);
  auto second = libaio.wait(ioCtx);
  assert(first.ready);
  assert(second.ready);
  assert(first.requestId == 8);
  assert(second.requestId == 9);
  assert(libaio.completedCount(ioCtx) == 0);

  libaio.submitRead(ioCtx, 11, 64, 1800);
  libaio.submitRead(ioCtx, 12, 96, 1900);
  libaio.notifyLowerCompletion(ioCtx, 11, 2000);
  libaio.notifyLowerCompletion(ioCtx, 12, 2100);

  std::vector<IGL::SimulatedLibaio::WaitResult> blocked =
      libaio.getEvents(ioCtx, 3, 4);
  assert(blocked.empty());
  assert(libaio.completedCount(ioCtx) == 2);

  std::vector<IGL::SimulatedLibaio::WaitResult> limited =
      libaio.getEvents(ioCtx, 2, 1);
  assert(limited.size() == 1);
  assert(limited[0].ready);
  assert(limited[0].requestId == 11);
  assert(libaio.completedCount(ioCtx) == 1);

  std::vector<IGL::SimulatedLibaio::WaitResult> rest =
      libaio.getEvents(ioCtx, 1, 2);
  assert(rest.size() == 1);
  assert(rest[0].ready);
  assert(rest[0].requestId == 12);
  assert(libaio.completedCount(ioCtx) == 0);

  std::vector<SimulatedLibaio::ReadSubmission> batch;
  batch.push_back(SimulatedLibaio::ReadSubmission{30, 128, 2600});
  batch.push_back(SimulatedLibaio::ReadSubmission{31, 256, 2610});
  libaio.submitReads(ioCtx, batch);
  assert(libaio.outstandingCount(ioCtx) == 2);

  libaio.notifyLowerCompletion(ioCtx, 30, 2800);
  libaio.notifyLowerCompletion(ioCtx, 31, 2900);

  std::vector<SimulatedLibaio::WaitResult> batchReady =
      libaio.getEvents(ioCtx, 2, 2);
  assert(batchReady.size() == 2);
  assert(batchReady[0].requestId == 30);
  assert(batchReady[1].requestId == 31);
  assert(libaio.completedCount(ioCtx) == 0);

  libaio.submitRead(ioCtx, 40, 64, 3000);
  std::vector<SimulatedLibaio::ReadSubmission> duplicateBatch;
  duplicateBatch.push_back(SimulatedLibaio::ReadSubmission{41, 64, 3010});
  duplicateBatch.push_back(SimulatedLibaio::ReadSubmission{40, 64, 3020});

  bool duplicateThrew = false;
  try {
    libaio.submitReads(ioCtx, duplicateBatch);
  } catch (const std::invalid_argument &) {
    duplicateThrew = true;
  }
  assert(duplicateThrew);
  assert(libaio.outstandingCount(ioCtx) == 1);

  libaio.notifyLowerCompletion(ioCtx, 40, 3100);
  auto preserved = libaio.wait(ioCtx);
  assert(preserved.ready);
  assert(preserved.requestId == 40);

  CPUStagedParams invalidParams = params;
  invalidParams.aioQD = 0;
  SimulatedLibaio invalidLibaio(invalidParams);
  auto badCtx = invalidLibaio.ioSetup(4);
  invalidLibaio.submitRead(badCtx, 10, 128, 2000);
  invalidLibaio.notifyLowerCompletion(badCtx, 10, 2100);

  bool threw = false;
  try {
    (void)invalidLibaio.wait(badCtx);
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  assert(threw);
  assert(invalidLibaio.completedCount(badCtx) == 1);
  assert(invalidLibaio.outstandingCount(badCtx) == 0);
  threw = false;
  try {
    (void)invalidLibaio.wait(badCtx);
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  assert(threw);
  assert(invalidLibaio.completedCount(badCtx) == 1);

  invalidLibaio.submitRead(badCtx, 20, 64, 2200);
  invalidLibaio.submitRead(badCtx, 21, 96, 2300);
  invalidLibaio.notifyLowerCompletion(badCtx, 20, 2400);
  invalidLibaio.notifyLowerCompletion(badCtx, 21, 2500);

  threw = false;
  try {
    (void)invalidLibaio.getEvents(badCtx, 2, 2);
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  assert(threw);
  assert(invalidLibaio.completedCount(badCtx) == 3);

  std::vector<SimulatedLibaio::ReadSubmission> invalidBatch;
  invalidBatch.push_back(SimulatedLibaio::ReadSubmission{50, 64, 2600});
  invalidBatch.push_back(SimulatedLibaio::ReadSubmission{51, 64, 2610});
  invalidLibaio.ioDestroy(badCtx);

  threw = false;
  try {
    invalidLibaio.submitReads(badCtx, invalidBatch);
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  assert(threw);

  libaio.ioDestroy(ioCtx);
  assert(!ioCtx.valid());
  assert(!badCtx.valid());
}
