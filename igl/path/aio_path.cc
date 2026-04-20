#include "igl/path/aio_path.hh"

#include <cassert>

namespace IGL {

AIOPath::AIOPath(Engine &e, BlockIOTarget &t, const CPUStagedParams &p)
    : engine(e),
      target(t),
      libaio(p),
      context(libaio.ioSetup(1)),
      visibleEvent(engine.allocateEvent(
          [this](uint64_t tick) { handleVisible(tick); })) {}

AIOPath::~AIOPath() {
  engine.deallocateEvent(visibleEvent);
  libaio.ioDestroy(context);
}

void AIOPath::submitIO(BIL::BIO &bio) {
  assert(outstanding.empty());

  outstanding.emplace_back();
  auto &entry = outstanding.back();

  entry.wrapped = bio;
  entry.originalCallback = bio.callback;
  entry.wrapped.callback = [this](uint64_t id) { handleCompletion(id); };

  libaio.submitRead(context, entry.wrapped.id, entry.wrapped.length,
                    engine.getCurrentTick());
  target.submitIO(entry.wrapped);
}

void AIOPath::printStats(std::ostream &out) {
  target.printStats(out);
}

void AIOPath::handleCompletion(uint64_t id) {
  assert(outstanding.size() == 1);

  auto &entry = outstanding.front();
  assert(entry.wrapped.id == id);

  libaio.notifyLowerCompletion(context, id, engine.getCurrentTick());

  const auto result = libaio.wait(context);
  assert(result.ready);
  assert(result.requestId == id);
  engine.scheduleEvent(visibleEvent, result.visibleTick);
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
