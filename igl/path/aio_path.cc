#include "igl/path/aio_path.hh"

#include <cassert>
namespace IGL {

AIOPath::AIOPath(Engine &e, BlockIOTarget &t, const CPUStagedParams &p)
    : engine(e),
      target(t),
      libaio(p),
      context(libaio.ioSetup(1024)) {}

AIOPath::~AIOPath() {
  for (auto &entry : outstanding) {
    if (entry.visibleEvent != 0) {
      engine.deallocateEvent(entry.visibleEvent);
    }
  }
  libaio.ioDestroy(context);
}

void AIOPath::submitIO(BIL::BIO &bio) {
  outstanding.emplace_back();
  auto entryIter = --outstanding.end();
  auto &entry = *entryIter;

  entry.wrapped = bio;
  entry.originalCallback = bio.callback;
  entry.wrapped.callback = [this](uint64_t id) { handleCompletion(id); };
  const uint64_t requestId = bio.id;
  entry.visibleEvent = engine.allocateEvent(
      [this, requestId](uint64_t) { handleVisible(requestId); });
  auto inserted = byRequestId.emplace(bio.id, entryIter);
  assert(inserted.second);

  const auto lowerSubmit = [this, entryIter](
                               const SimulatedKernelAioPath::LowerSubmission &) {
    target.submitIO(entryIter->wrapped);
  };

  libaio.submitRead(context, entry.wrapped.id, entry.wrapped.length,
                    engine.getCurrentTick(), lowerSubmit);
}

void AIOPath::printStats(std::ostream &out) {
  target.printStats(out);
}

void AIOPath::handleCompletion(uint64_t id) {
  libaio.notifyLowerCompletion(context, id, engine.getCurrentTick());
  const size_t readyCount = libaio.completedCount(context);
  const auto results = libaio.getEvents(context, 1, readyCount);

  for (const auto &result : results) {
    auto iter = byRequestId.find(result.requestId);
    assert(iter != byRequestId.end());

    auto &entry = *iter->second;
    assert(!entry.visibleScheduled);
    entry.visibleScheduled = true;
    engine.scheduleEvent(entry.visibleEvent, result.visibleTick);
  }
}

void AIOPath::handleVisible(uint64_t id) {
  auto iter = byRequestId.find(id);
  assert(iter != byRequestId.end());

  auto listIter = iter->second;
  auto entry = *listIter;
  engine.deallocateEvent(entry.visibleEvent);
  outstanding.erase(listIter);
  byRequestId.erase(iter);

  if (entry.originalCallback) {
    entry.originalCallback(entry.wrapped.id);
  }
}

}  // namespace IGL
