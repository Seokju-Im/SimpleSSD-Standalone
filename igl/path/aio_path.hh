#pragma once

#include <functional>
#include <list>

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
  };

  Engine &engine;
  BlockIOTarget &target;
  SimulatedLibaio libaio;
  SimulatedLibaio::ContextHandle context;
  SimpleSSD::Event visibleEvent;
  std::list<OutstandingIO> outstanding;

  void handleCompletion(uint64_t);
  void handleVisible(uint64_t);

 public:
  AIOPath(Engine &, BlockIOTarget &, const CPUStagedParams &);
  ~AIOPath() override;

  void submitIO(BIL::BIO &) override;
  void printStats(std::ostream &) override;
};

}  // namespace IGL
