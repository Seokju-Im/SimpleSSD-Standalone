#pragma once

#include <functional>
#include <list>
#include <unordered_map>

#include "igl/path/block_io_target.hh"
#include "igl/path/cpu_staged_model.hh"
#include "igl/path/simulated_libaio.hh"
#include "igl/path/software_path_interface.hh"
#include "sim/engine.hh"

namespace IGL {

class AIOPath : public SoftwarePathInterface {
 private:
  struct OutstandingIO {
    BIL::BIO wrapped;
    std::function<void(uint64_t)> originalCallback;
    SimpleSSD::Event visibleEvent;
    bool visibleScheduled;

    OutstandingIO() : visibleEvent(0), visibleScheduled(false) {}
  };

  Engine &engine;
  BlockIOTarget &target;
  // Lower submission is delegated through SimulatedLibaio so this wrapper
  // only owns completion-to-visible bookkeeping.
  SimulatedLibaio libaio;
  SimulatedLibaio::ContextHandle context;
  std::list<OutstandingIO> outstanding;
  std::unordered_map<uint64_t, std::list<OutstandingIO>::iterator> byRequestId;

  void handleCompletion(uint64_t);
  void handleVisible(uint64_t);

 public:
  AIOPath(Engine &, BlockIOTarget &, const CPUStagedParams &);
  ~AIOPath() override;

  void submitIO(BIL::BIO &) override;
  void printStats(std::ostream &) override;
};

}  // namespace IGL
