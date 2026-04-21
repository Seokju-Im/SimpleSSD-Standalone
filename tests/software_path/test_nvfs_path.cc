#include <cassert>
#include <cstdint>
#include <sstream>
#include <vector>

#include "igl/path/nvfs_path.hh"
#include "simplessd/sim/trace.hh"

namespace {

class FakeTarget : public IGL::BlockIOTarget {
 public:
  std::vector<BIL::BIO *> submittedBIOs;

  void submitIO(BIL::BIO &bio) override { submittedBIOs.push_back(&bio); }

  void printStats(std::ostream &out) override { out << "fake-target-stats"; }
};

}  // namespace

void runNVFSPathTests() {
  Engine engine;
  FakeTarget target;
  IGL::NVFSPath path(engine, target);

  BIL::BIO bio;
  bio.id = 42;
  bio.type = BIL::BIO_READ;
  bio.offset = 4096;
  bio.length = 4096;

  bool userCallbackFired = false;
  uint64_t callbackTick = 0;
  bio.callback = [&](uint64_t) {
    userCallbackFired = true;
    callbackTick = engine.getCurrentTick();
  };

  path.submitIO(bio);
  assert(target.submittedBIOs.size() == 1);
  assert(!userCallbackFired);

  target.submittedBIOs[0]->callback(target.submittedBIOs[0]->id);
  while (engine.doNextEvent()) {
  }

  assert(userCallbackFired);
  assert(callbackTick == 500);
}
