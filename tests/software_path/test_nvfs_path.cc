#include <cassert>
#include <cstdint>
#include <functional>
#include <sstream>
#include <vector>

#include "igl/path/nvfs_path.hh"
#include "igl/path/path_visibility_result.hh"
#include "simplessd/sim/trace.hh"

namespace {

class FakeTarget : public IGL::BlockIOTarget {
 public:
  std::vector<BIL::BIO *> submittedBIOs;
  std::vector<std::function<void(uint64_t)>> submittedCallbacks;
  std::vector<BIL::BIO> submittedCopies;
  uint32_t submitCount = 0;
  uint32_t printStatsCount = 0;
  bool invokeCallbackImmediately = false;

  void submitIO(BIL::BIO &bio) override {
    submittedBIOs.push_back(&bio);
    submittedCallbacks.push_back(bio.callback);
    submittedCopies.push_back(bio);
    submitCount++;
    if (invokeCallbackImmediately && bio.callback) {
      bio.callback(bio.id);
    }
  }

  void printStats(std::ostream &out) override {
    printStatsCount++;
    out << "fake-target-stats";
  }
};

}  // namespace

void runNVFSPathTests() {
  Engine engine;
  FakeTarget target;
  std::vector<uint64_t> callbackOrder;
  std::vector<uint64_t> callbackTicks;

  BIL::BIO bio;
  bio.id = 42;
  bio.type = BIL::BIO_READ;
  bio.offset = 4096;
  bio.length = 4096;
  bio.callback = [&](uint64_t id) {
    callbackOrder.push_back(id);
    callbackTicks.push_back(engine.getCurrentTick());
  };

  BIL::BIO bio2;
  bio2.id = 43;
  bio2.type = BIL::BIO_READ;
  bio2.offset = 8192;
  bio2.length = 2048;
  bio2.callback = [&](uint64_t id) {
    callbackOrder.push_back(id);
    callbackTicks.push_back(engine.getCurrentTick());
  };

  {
    IGL::NVFSPath path(engine, target);

    path.submitIO(bio);
    path.submitIO(bio2);

    assert(target.submitCount == 2);
    assert(target.submittedBIOs.size() == 2);
    assert(target.submittedCallbacks.size() == 2);
    assert(target.submittedCopies.size() == 2);

    assert(target.submittedBIOs[0] != &bio);
    assert(target.submittedBIOs[1] != &bio2);
    assert(target.submittedCopies[0].id == bio.id);
    assert(target.submittedCopies[0].type == bio.type);
    assert(target.submittedCopies[0].offset == bio.offset);
    assert(target.submittedCopies[0].length == bio.length);
    assert(target.submittedCopies[1].id == bio2.id);
    assert(target.submittedCopies[1].type == bio2.type);
    assert(target.submittedCopies[1].offset == bio2.offset);
    assert(target.submittedCopies[1].length == bio2.length);

    std::ostringstream out;
    path.printStats(out);
    assert(target.printStatsCount == 1);
    assert(out.str() == "fake-target-stats");

    assert(callbackOrder.empty());
    target.submittedCallbacks[1](target.submittedCopies[1].id);
    assert(callbackOrder.empty());
    target.submittedCallbacks[0](target.submittedCopies[0].id);
    assert(callbackOrder.empty());

    while (engine.doNextEvent()) {
    }

    assert(callbackOrder.size() == 2);
    assert(callbackOrder[0] == bio2.id);
    assert(callbackOrder[1] == bio.id);
    assert(callbackTicks.size() == 2);
    assert(callbackTicks[0] == 500);
    assert(callbackTicks[1] == 500);
  }

  {
    FakeTarget visibilityTarget;
    std::vector<IGL::PathVisibilityResult> results;

    BIL::BIO visibilityBio;
    visibilityBio.id = 77;
    visibilityBio.type = BIL::BIO_READ;
    visibilityBio.offset = 16384;
    visibilityBio.length = 1024;
    visibilityBio.callback = [&](uint64_t) {};

    IGL::NVFSPath path(
        engine, visibilityTarget,
        [&](const IGL::PathVisibilityResult &result) { results.push_back(result); });

    path.submitIO(visibilityBio);
    assert(results.empty());

    const uint64_t lowerDoneTick = engine.getCurrentTick();
    visibilityTarget.submittedCallbacks[0](visibilityTarget.submittedCopies[0].id);

    assert(results.size() == 1);
    assert(results[0].requestId == visibilityBio.id);
    assert(results[0].pathClass == IGL::PathClass::DirectGds);
    assert(results[0].storageDoneTick == lowerDoneTick);
    assert(results[0].gpuArrivedTick == lowerDoneTick);
    assert(results[0].visibleTick == lowerDoneTick + 500);
  }

  {
    FakeTarget immediateTarget;
    immediateTarget.invokeCallbackImmediately = true;
    std::vector<uint64_t> immediateOrder;

    BIL::BIO bioImmediate;
    bioImmediate.id = 55;
    bioImmediate.type = BIL::BIO_READ;
    bioImmediate.offset = 2048;
    bioImmediate.length = 1024;
    bioImmediate.callback = [&](uint64_t id) { immediateOrder.push_back(id); };

    IGL::NVFSPath path(engine, immediateTarget);
    path.submitIO(bioImmediate);

    assert(immediateTarget.submitCount == 1);
    assert(immediateOrder.empty());

    while (engine.doNextEvent()) {
    }

    assert(immediateOrder.size() == 1);
    assert(immediateOrder[0] == bioImmediate.id);
  }

  bool postDestroyCallbackFired = false;
  BIL::BIO bio3;
  bio3.id = 44;
  bio3.type = BIL::BIO_READ;
  bio3.offset = 12288;
  bio3.length = 1024;
  bio3.callback = [&](uint64_t) { postDestroyCallbackFired = true; };

  std::function<void(uint64_t)> lateCallback;
  uint64_t lateRequestId = 0;
  {
    IGL::NVFSPath path(engine, target);

    path.submitIO(bio3);
    lateCallback = target.submittedCallbacks.back();
    lateRequestId = target.submittedCopies.back().id;
  }

  lateCallback(lateRequestId);
  assert(!postDestroyCallbackFired);
  assert(!engine.doNextEvent());
}
