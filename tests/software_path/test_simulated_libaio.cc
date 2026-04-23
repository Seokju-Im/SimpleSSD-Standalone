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
  std::vector<uint64_t> loweredIds;
  libaio.submitRead(
      ioCtx, 101, 700, 1000,
      [&](const IGL::SimulatedKernelAioPath::LowerSubmission &submission) {
        loweredIds.push_back(submission.requestId);
      });
  assert(loweredIds.size() == 1);
  assert(loweredIds[0] == 101);
  libaio.notifyLowerCompletion(ioCtx, 101, 1300);
  auto loweredDone = libaio.wait(ioCtx);
  assert(loweredDone.ready);
  assert(loweredDone.requestId == 101);
  assert(loweredDone.storageDoneTick == 1300);
  assert(loweredDone.gpuArrivedTick >= loweredDone.storageDoneTick);
  assert(loweredDone.visibleTick >= loweredDone.gpuArrivedTick);
  assert(loweredDone.visibleTick > 1300);
  assert(libaio.completedCount(ioCtx) == 0);

  std::vector<SimulatedLibaio::ReadSubmission> lowerBatch;
  lowerBatch.push_back(SimulatedLibaio::ReadSubmission{102, 64, 1400});
  lowerBatch.push_back(SimulatedLibaio::ReadSubmission{103, 96, 1410});
  std::vector<uint64_t> loweredBatchIds;
  size_t loweredSubmitted = libaio.submitReads(
      ioCtx, lowerBatch,
      [&](const IGL::SimulatedKernelAioPath::LowerSubmission &submission) {
        loweredBatchIds.push_back(submission.requestId);
      });
  assert(loweredSubmitted == 2);
  assert(loweredBatchIds.size() == 2);
  assert(loweredBatchIds[0] == 102);
  assert(loweredBatchIds[1] == 103);
  libaio.notifyLowerCompletion(ioCtx, 102, 1500);
  libaio.notifyLowerCompletion(ioCtx, 103, 1510);
  auto loweredFirst = libaio.wait(ioCtx);
  auto loweredSecond = libaio.wait(ioCtx);
  assert(loweredFirst.ready);
  assert(loweredSecond.ready);
  assert(loweredFirst.requestId == 102);
  assert(loweredSecond.requestId == 103);
  assert(loweredFirst.storageDoneTick == 1500);
  assert(loweredFirst.gpuArrivedTick >= loweredFirst.storageDoneTick);
  assert(loweredFirst.visibleTick >= loweredFirst.gpuArrivedTick);
  assert(loweredSecond.storageDoneTick == 1510);
  assert(loweredSecond.gpuArrivedTick >= loweredSecond.storageDoneTick);
  assert(loweredSecond.visibleTick >= loweredSecond.gpuArrivedTick);
  assert(loweredSecond.visibleTick > 1510);

  libaio.submitRead(ioCtx, 7, 700, 1000);
  assert(libaio.outstandingCount(ioCtx) == 1);
  assert(libaio.completedCount(ioCtx) == 0);

  libaio.notifyLowerCompletion(ioCtx, 7, 1300);
  assert(libaio.outstandingCount(ioCtx) == 0);
  assert(libaio.completedCount(ioCtx) == 1);

  auto done = libaio.wait(ioCtx);
  assert(done.ready);
  assert(done.requestId == 7);
  assert(done.storageDoneTick == 1300);
  assert(done.gpuArrivedTick >= done.storageDoneTick);
  assert(done.visibleTick >= done.gpuArrivedTick);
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
  assert(first.storageDoneTick == 1600);
  assert(second.storageDoneTick == 1700);
  assert(libaio.completedCount(ioCtx) == 0);

  libaio.submitRead(ioCtx, 11, 64, 1800);
  libaio.submitRead(ioCtx, 12, 96, 1900);
  libaio.notifyLowerCompletion(ioCtx, 11, 2000);
  libaio.notifyLowerCompletion(ioCtx, 12, 2100);

  auto blocked = libaio.getEventsWithTimeout(ioCtx, 3, 4, false);
  assert(blocked.events.empty());
  assert(blocked.wouldBlock);
  assert(!blocked.timedOut);
  assert(libaio.completedCount(ioCtx) == 2);

  std::vector<IGL::SimulatedLibaio::WaitResult> limited =
      libaio.getEvents(ioCtx, 2, 1);
  assert(limited.size() == 1);
  assert(limited[0].ready);
  assert(limited[0].requestId == 11);
  assert(limited[0].storageDoneTick == 2000);
  assert(libaio.completedCount(ioCtx) == 1);

  std::vector<IGL::SimulatedLibaio::WaitResult> rest =
      libaio.getEvents(ioCtx, 1, 2);
  assert(rest.size() == 1);
  assert(rest[0].ready);
  assert(rest[0].requestId == 12);
  assert(rest[0].storageDoneTick == 2100);
  assert(libaio.completedCount(ioCtx) == 0);

  libaio.submitRead(ioCtx, 13, 64, 2200);
  libaio.submitRead(ioCtx, 14, 96, 2300);
  libaio.notifyLowerCompletion(ioCtx, 13, 2400);

  auto wouldBlock = libaio.getEventsWithTimeout(ioCtx, 2, 2, false);
  assert(wouldBlock.events.empty());
  assert(wouldBlock.wouldBlock);
  assert(!wouldBlock.timedOut);
  assert(libaio.completedCount(ioCtx) == 1);

  auto timedOut = libaio.getEventsWithTimeout(ioCtx, 2, 2, true);
  assert(timedOut.events.size() == 1);
  assert(timedOut.events[0].ready);
  assert(timedOut.events[0].requestId == 13);
  assert(timedOut.events[0].storageDoneTick == 2400);
  assert(!timedOut.wouldBlock);
  assert(timedOut.timedOut);
  assert(libaio.completedCount(ioCtx) == 0);

  libaio.notifyLowerCompletion(ioCtx, 14, 2500);
  auto leftover = libaio.wait(ioCtx);
  assert(leftover.ready);
  assert(leftover.requestId == 14);

  std::vector<SimulatedLibaio::ReadSubmission> batch;
  batch.push_back(SimulatedLibaio::ReadSubmission{30, 128, 2600});
  batch.push_back(SimulatedLibaio::ReadSubmission{31, 256, 2610});
  size_t batchSubmitted = libaio.submitReads(ioCtx, batch);
  assert(batchSubmitted == 2);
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

  auto partialCtx = libaio.ioSetup(2);
  libaio.submitRead(partialCtx, 60, 64, 3200);

  std::vector<SimulatedLibaio::ReadSubmission> partialBatch;
  partialBatch.push_back(SimulatedLibaio::ReadSubmission{61, 64, 3210});
  partialBatch.push_back(SimulatedLibaio::ReadSubmission{62, 64, 3220});
  size_t partiallySubmitted = libaio.submitReads(partialCtx, partialBatch);
  assert(partiallySubmitted == 1);
  assert(libaio.outstandingCount(partialCtx) == 2);

  std::vector<SimulatedLibaio::ReadSubmission> fullBatch;
  fullBatch.push_back(SimulatedLibaio::ReadSubmission{63, 64, 3230});
  fullBatch.push_back(SimulatedLibaio::ReadSubmission{64, 64, 3240});
  bool resourceThrew = false;
  try {
    (void)libaio.submitReads(partialCtx, fullBatch);
  } catch (const std::runtime_error &) {
    resourceThrew = true;
  }
  assert(resourceThrew);

  libaio.notifyLowerCompletion(partialCtx, 60, 3300);
  libaio.notifyLowerCompletion(partialCtx, 61, 3400);
  auto partialFirst = libaio.wait(partialCtx);
  auto partialSecond = libaio.wait(partialCtx);
  assert(partialFirst.ready);
  assert(partialSecond.ready);
  assert(partialFirst.requestId == 60);
  assert(partialSecond.requestId == 61);

  libaio.ioDestroy(partialCtx);
  assert(!partialCtx.valid());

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
    (void)invalidLibaio.submitReads(badCtx, invalidBatch);
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  assert(threw);

  libaio.ioDestroy(ioCtx);
  assert(!ioCtx.valid());
  assert(!badCtx.valid());
}
