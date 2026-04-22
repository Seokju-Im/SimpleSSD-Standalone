#include <cassert>
#include <cstdarg>
#include <cstdint>
#include <exception>
#include <sstream>
#include <vector>

#include "igl/path/aio_path.hh"
#include "simplessd/sim/trace.hh"

void runAIOPathTests();

namespace SimpleSSD {

void debugprint(LOG_ID, const char *, ...) {}

void debugprint(LOG_ID, const uint8_t *, uint64_t) {}

void warn(const char *, ...) {}

void info(const char *, ...) {}

void panic(const char *, ...) {
  std::terminate();
}

}  // namespace SimpleSSD

namespace {

class FakeTarget : public IGL::BlockIOTarget {
 public:
  std::vector<BIL::BIO *> submittedBIOs;
  uint32_t submitCount = 0;
  uint32_t printStatsCount = 0;

  void submitIO(BIL::BIO &bio) override {
    submittedBIOs.push_back(&bio);
    submitCount++;
  }

  void printStats(std::ostream &out) override {
    printStatsCount++;
    out << "fake-target-stats";
  }
};

}  // namespace

void runAIOPathTests() {
  Engine engine;
  FakeTarget target;

  IGL::CPUStagedParams params;
  params.aioBlockSize = 256;
  params.aioQD = 2;
  params.stagingCapacityBytes = 512;
  params.stagingServiceBWBytesPerNs = 10.0;
  params.copyBWBytesPerNs = 1.0;
  params.gapFixedNs = 10;

  IGL::AIOPath path(engine, target, params);

  BIL::BIO bio;
  bio.id = 7;
  bio.type = BIL::BIO_READ;
  bio.offset = 4096;
  bio.length = 700;

  BIL::BIO bio2;
  bio2.id = 8;
  bio2.type = BIL::BIO_READ;
  bio2.offset = 8192;
  bio2.length = 256;

  bool userCallbackFired = false;
  uint64_t userCallbackId = 0;
  uint64_t userCallbackTick = 0;
  std::vector<uint64_t> callbackOrder;
  std::vector<uint64_t> callbackTicks;
  bio.callback = [&](uint64_t id) {
    userCallbackFired = true;
    userCallbackId = id;
    userCallbackTick = engine.getCurrentTick();
    callbackOrder.push_back(id);
    callbackTicks.push_back(userCallbackTick);
  };
  bool userCallback2Fired = false;
  uint64_t userCallback2Id = 0;
  uint64_t userCallback2Tick = 0;
  bio2.callback = [&](uint64_t id) {
    userCallback2Fired = true;
    userCallback2Id = id;
    userCallback2Tick = engine.getCurrentTick();
    callbackOrder.push_back(id);
    callbackTicks.push_back(userCallback2Tick);
  };

  path.submitIO(bio);
  assert(target.submitCount == 1);
  assert(target.submittedBIOs.size() == 1);
  assert(target.submittedBIOs[0] != &bio);
  assert(target.submittedBIOs[0]->id == bio.id);
  assert(target.submittedBIOs[0]->offset == bio.offset);
  assert(target.submittedBIOs[0]->length == bio.length);

  path.submitIO(bio2);

  assert(target.submitCount == 2);
  assert(target.submittedBIOs.size() == 2);
  assert(target.submittedBIOs[1] != &bio2);
  assert(target.submittedBIOs[1]->id == bio2.id);
  assert(target.submittedBIOs[1]->offset == bio2.offset);
  assert(target.submittedBIOs[1]->length == bio2.length);
  assert(!userCallbackFired);
  assert(!userCallback2Fired);

  target.submittedBIOs[1]->callback(target.submittedBIOs[1]->id);
  target.submittedBIOs[0]->callback(target.submittedBIOs[0]->id);

  assert(!userCallbackFired);
  assert(!userCallback2Fired);
  assert(engine.getCurrentTick() == 0);

  const auto expected = IGL::modelCPUStaged(0, bio.length, params);
  const auto expected2 = IGL::modelCPUStaged(0, bio2.length, params);

  while (engine.doNextEvent()) {
  }

  assert(target.submitCount == 2);
  assert(callbackOrder.size() == 2);
  assert(callbackOrder[0] == bio2.id);
  assert(callbackOrder[1] == bio.id);
  assert(callbackTicks.size() == 2);
  assert(callbackTicks[0] == expected2.visibleNs);
  assert(callbackTicks[1] == expected.visibleNs);
  assert(userCallbackFired);
  assert(userCallbackId == bio.id);
  assert(userCallbackTick == expected.visibleNs);
  assert(userCallback2Fired);
  assert(userCallback2Id == bio2.id);
  assert(userCallback2Tick == expected2.visibleNs);

  std::ostringstream out;
  path.printStats(out);
  assert(target.printStatsCount == 1);
  assert(out.str().find("fake-target-stats") != std::string::npos);
}
