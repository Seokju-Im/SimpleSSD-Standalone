#include <cassert>
#include <cstdarg>
#include <cstdint>
#include <exception>

#include "igl/path/aio_path.hh"
#include "simplessd/sim/trace.hh"

void runCPUSTagedModelTests();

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
  BIL::BIO *lastBIO = nullptr;
  uint32_t submitCount = 0;

  void submitIO(BIL::BIO &bio) override {
    lastBIO = &bio;
    submitCount++;
  }
};

}  // namespace

int main() {
  runCPUSTagedModelTests();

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

  bool userCallbackFired = false;
  uint64_t userCallbackId = 0;
  uint64_t userCallbackTick = 0;
  bio.callback = [&](uint64_t id) {
    userCallbackFired = true;
    userCallbackId = id;
    userCallbackTick = engine.getCurrentTick();
  };

  path.submitIO(bio);

  assert(target.submitCount == 1);
  assert(target.lastBIO != nullptr);
  assert(target.lastBIO != &bio);
  assert(target.lastBIO->id == bio.id);
  assert(target.lastBIO->offset == bio.offset);
  assert(target.lastBIO->length == bio.length);
  assert(!userCallbackFired);

  target.lastBIO->callback(target.lastBIO->id);

  assert(!userCallbackFired);
  assert(engine.getCurrentTick() == 0);

  const auto expected = IGL::modelCPUStaged(0, bio.length, params);

  while (engine.doNextEvent()) {
  }

  assert(userCallbackFired);
  assert(userCallbackId == bio.id);
  assert(userCallbackTick == expected.visibleNs);

  return 0;
}
