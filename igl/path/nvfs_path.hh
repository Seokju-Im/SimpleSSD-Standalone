#pragma once

#include <atomic>
#include <functional>
#include <list>
#include <memory>
#include <unordered_map>

#include "igl/path/block_io_target.hh"
#include "igl/path/direct_gds_runtime_path.hh"
#include "igl/path/path_visibility_result.hh"
#include "igl/path/simulated_cufile.hh"
#include "igl/path/simulated_nvfs.hh"
#include "igl/path/software_path_interface.hh"
#include "sim/engine.hh"

namespace IGL {

class NVFSPath : public SoftwarePathInterface {
 private:
  struct CallbackGate {
    std::atomic<bool> alive{true};
  };

  struct OutstandingIO {
    BIL::BIO wrapped;
    std::function<void(uint64_t)> originalCallback;
    SimpleSSD::Event visibleEvent;
    bool visibleScheduled;

    OutstandingIO() : visibleEvent(0), visibleScheduled(false) {}
  };

  Engine &engine;
  BlockIOTarget &target;
  SimulatedNvfs nvfs;
  DirectGdsRuntimePath runtime;
  SimulatedCuFile cufile;
  SimulatedNvfs::ContextHandle context;
  SimulatedCuFile::FileHandle fileHandle;
  PathVisibilitySink visibilitySink;
  std::shared_ptr<CallbackGate> callbackGate;
  std::list<OutstandingIO> outstanding;
  std::unordered_map<uint64_t, std::list<OutstandingIO>::iterator> byRequestId;

  void handleCompletion(uint64_t);
  void handleVisible(uint64_t);

 public:
  explicit NVFSPath(Engine &, BlockIOTarget &, PathVisibilitySink visibilitySink = {});
  ~NVFSPath() override;

  void submitIO(BIL::BIO &) override;
  void printStats(std::ostream &) override;
};

}  // namespace IGL
