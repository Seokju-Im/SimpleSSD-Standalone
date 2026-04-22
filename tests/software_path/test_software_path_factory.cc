#include <cassert>
#include <memory>
#include <functional>
#include <vector>

#include "igl/path/aio_path.hh"
#include "igl/path/nvfs_path.hh"
#include "igl/path/path_visibility_result.hh"
#include "sim/software_path_factory.hh"

namespace {

class FakeTarget : public IGL::BlockIOTarget {
 public:
  std::vector<std::function<void(uint64_t)>> callbacks;
  std::vector<BIL::BIO> submittedCopies;

  void submitIO(BIL::BIO &bio) override {
    callbacks.push_back(bio.callback);
    submittedCopies.push_back(bio);
  }
  void printStats(std::ostream &) override {}
};

}  // namespace

void runSoftwarePathFactoryTests() {
  Config globalConfig;
  FakeTarget target;
  Engine engine;

  {
    globalConfig.update();
    std::unique_ptr<IGL::SoftwarePathInterface> path =
        makeSoftwarePath(globalConfig, engine, target);
    assert(dynamic_cast<IGL::AIOPath *>(path.get()) != nullptr);
  }

  {
    globalConfig.update();
    std::vector<IGL::PathVisibilityResult> results;
    std::unique_ptr<IGL::SoftwarePathInterface> path = makeSoftwarePath(
        globalConfig, engine, target,
        [&](const IGL::PathVisibilityResult &result) { results.push_back(result); });
    assert(dynamic_cast<IGL::AIOPath *>(path.get()) != nullptr);

    BIL::BIO bio;
    bio.id = 91;
    bio.type = BIL::BIO_READ;
    bio.offset = 4096;
    bio.length = 700;
    bio.callback = [&](uint64_t) {};

    path->submitIO(bio);
    assert(results.empty());
    assert(!target.callbacks.empty());
    target.callbacks.back()(target.submittedCopies.back().id);
    assert(results.size() == 1);
    assert(results[0].requestId == bio.id);
    assert(results[0].pathClass == IGL::PathClass::CpuStagedAio);
  }

  {
    bool handled = globalConfig.setConfig("SoftwarePath", "nvfs");
    assert(handled);
    globalConfig.update();

    std::unique_ptr<IGL::SoftwarePathInterface> path =
        makeSoftwarePath(globalConfig, engine, target);
    assert(dynamic_cast<IGL::NVFSPath *>(path.get()) != nullptr);
  }

  {
    bool handled = globalConfig.setConfig("SoftwarePath", "nvfs");
    assert(handled);
    globalConfig.update();

    std::vector<IGL::PathVisibilityResult> results;
    std::unique_ptr<IGL::SoftwarePathInterface> path = makeSoftwarePath(
        globalConfig, engine, target,
        [&](const IGL::PathVisibilityResult &result) { results.push_back(result); });
    assert(dynamic_cast<IGL::NVFSPath *>(path.get()) != nullptr);

    BIL::BIO bio;
    bio.id = 92;
    bio.type = BIL::BIO_READ;
    bio.offset = 8192;
    bio.length = 1024;
    bio.callback = [&](uint64_t) {};

    path->submitIO(bio);
    assert(results.empty());
    assert(!target.callbacks.empty());
    target.callbacks.back()(target.submittedCopies.back().id);
    assert(results.size() == 1);
    assert(results[0].requestId == bio.id);
    assert(results[0].pathClass == IGL::PathClass::DirectGds);
  }
}
