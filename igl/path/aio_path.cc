#include "igl/path/aio_path.hh"

#include <cassert>

namespace IGL {

AIOPath::AIOPath(Engine &e, BlockIOTarget &t, const CPUStagedParams &p)
    : engine(e),
      target(t),
      params(p),
      visibleEvent(engine.allocateEvent(
          [this](uint64_t tick) { handleVisible(tick); })) {}

AIOPath::~AIOPath() {
  engine.deallocateEvent(visibleEvent);
}

void AIOPath::submitIO(BIL::BIO &bio) {
  assert(outstanding.empty());

  outstanding.emplace_back();
  auto &entry = outstanding.back();

  entry.wrapped = bio;
  entry.originalCallback = bio.callback;
  entry.wrapped.callback = [this](uint64_t id) { handleCompletion(id); };

  target.submitIO(entry.wrapped);
}

void AIOPath::printStats(std::ostream &out) {
  target.printStats(out);
}

void AIOPath::handleCompletion(uint64_t id) {
  assert(outstanding.size() == 1);

  auto &entry = outstanding.front();
  assert(entry.wrapped.id == id);

  entry.visibleNs =
      modelCPUStaged(engine.getCurrentTick(), entry.wrapped.length, params)
          .visibleNs;
  engine.scheduleEvent(visibleEvent, entry.visibleNs);
}

void AIOPath::handleVisible(uint64_t) {
  assert(outstanding.size() == 1);

  auto entry = outstanding.front();
  outstanding.pop_front();

  if (entry.originalCallback) {
    entry.originalCallback(entry.wrapped.id);
  }
}

}  // namespace IGL
