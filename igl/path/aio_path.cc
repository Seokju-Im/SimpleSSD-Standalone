#include "igl/path/aio_path.hh"

#include <cassert>
#include <memory>
#include <utility>

namespace IGL {

AIOPath::AIOPath(Engine &e,
                 BlockIOTarget &t,
                 const CPUStagedParams &p,
                 LowerSubmitObserver lowerSubmitObserver,
                 PathVisibilitySink visibilitySink)
    : engine(e),
      target(t),
      libaio(p, std::move(lowerSubmitObserver)),
      context(libaio.ioSetup(p.aioQD)),
      visibilitySink(std::move(visibilitySink)),
      callbackGate(std::make_shared<CallbackGate>()) {}

AIOPath::~AIOPath() {
  if (callbackGate) {
    callbackGate->alive.store(false, std::memory_order_release);
  }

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
  const uint64_t requestId = bio.id;
  auto inserted = byRequestId.emplace(bio.id, entryIter);
  assert(inserted.second);

  const auto gate = callbackGate;
  entry.wrapped.callback = [this, gate](uint64_t id) {
    if (!gate || !gate->alive.load(std::memory_order_acquire)) {
      return;
    }
    handleCompletion(id);
  };
  entry.visibleEvent = engine.allocateEvent([this, gate, requestId](uint64_t) {
    if (!gate || !gate->alive.load(std::memory_order_acquire)) {
      return;
    }
    handleVisible(requestId);
  });

  const auto lowerSubmit = [this, entryIter](
                               const SimulatedKernelAioPath::LowerSubmission &) {
    target.submitIO(entryIter->wrapped);
  };

  try {
    libaio.submitRead(context, entry.wrapped.id, entry.wrapped.length,
                      engine.getCurrentTick(), lowerSubmit);
  } catch (...) {
    if (entry.visibleEvent != 0) {
      engine.deallocateEvent(entry.visibleEvent);
      entry.visibleEvent = 0;
    }
    byRequestId.erase(inserted.first);
    outstanding.erase(entryIter);
    throw;
  }
}

void AIOPath::printStats(std::ostream &out) {
  target.printStats(out);
}

void AIOPath::handleCompletion(uint64_t id) {
  libaio.notifyLowerCompletion(context, id, engine.getCurrentTick());
  const size_t readyCount = libaio.completedCount(context);
  const auto results = libaio.getEvents(context, 1, readyCount);

  for (const auto &result : results) {
    if (visibilitySink) {
      visibilitySink(PathVisibilityResult{
          result.requestId, PathClass::CpuStagedAio, result.storageDoneTick,
          result.gpuArrivedTick, result.visibleTick});
    }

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
