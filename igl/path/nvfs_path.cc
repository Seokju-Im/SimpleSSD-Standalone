#include "igl/path/nvfs_path.hh"

#include <cassert>
#include <memory>
#include <limits>

namespace IGL {

NVFSPath::NVFSPath(Engine &e, BlockIOTarget &t, PathVisibilitySink visibilitySink)
    : engine(e),
      target(t),
      nvfs(),
      runtime(DirectGdsRuntimeParams{}),
      cufile(nvfs, runtime),
      context(cufile.driverOpen()),
      fileHandle(cufile.handleRegister(context, 0)),
      visibilitySink(std::move(visibilitySink)),
      callbackGate(std::make_shared<CallbackGate>()) {
  // The wrapper models a single synthetic file backed by the full registered
  // GPU address space so tests can focus on callback and visibility behavior.
  cufile.bufRegister(context, 0, std::numeric_limits<uint64_t>::max());
}

NVFSPath::~NVFSPath() {
  if (callbackGate) {
    callbackGate->alive.store(false, std::memory_order_release);
  }

  for (auto &entry : outstanding) {
    if (entry.visibleEvent != 0) {
      engine.deallocateEvent(entry.visibleEvent);
    }
  }

  if (context.valid()) {
    cufile.bufDeregister(context, 0);
    cufile.handleDeregister(context, fileHandle);
    cufile.driverClose(context);
  }
}

void NVFSPath::submitIO(BIL::BIO &bio) {
  outstanding.emplace_back();
  auto entryIter = --outstanding.end();
  auto &entry = *entryIter;
  const auto gate = callbackGate;

  entry.wrapped = bio;
  entry.originalCallback = bio.callback;
  entry.wrapped.callback = [this, gate](uint64_t id) {
    if (!gate || !gate->alive.load(std::memory_order_acquire)) {
      return;
    }
    handleCompletion(id);
  };

  const uint64_t requestId = bio.id;
  auto inserted = byRequestId.emplace(requestId, entryIter);
  assert(inserted.second);

  entry.visibleEvent = engine.allocateEvent([this, gate, requestId](uint64_t) {
    if (!gate || !gate->alive.load(std::memory_order_acquire)) {
      return;
    }
    handleVisible(requestId);
  });

  const auto lowerSubmit = [this, entryIter](const SimulatedNvfs::LowerReadRequest &) {
    target.submitIO(entryIter->wrapped);
  };

  try {
    const bool submitted = cufile.read(context, fileHandle, requestId, 0,
                                       entry.wrapped.length, 0, 0,
                                       engine.getCurrentTick(), lowerSubmit);
    assert(submitted);
  } catch (...) {
    if (entry.visibleEvent != 0) {
      engine.deallocateEvent(entry.visibleEvent);
      entry.visibleEvent = 0;
    }
    byRequestId.erase(requestId);
    outstanding.erase(entryIter);
    throw;
  }
}

void NVFSPath::printStats(std::ostream &out) {
  target.printStats(out);
}

void NVFSPath::handleCompletion(uint64_t id) {
  cufile.notifyLowerCompletion(context, id, engine.getCurrentTick());

  auto done = cufile.wait(context);
  assert(done.ready);

  if (visibilitySink) {
    visibilitySink(PathVisibilityResult{
        done.requestId, PathClass::DirectGds, done.storageDoneTick,
        done.gpuArrivedTick, done.visibleTick});
  }

  auto iter = byRequestId.find(done.requestId);
  assert(iter != byRequestId.end());

  auto &entry = *iter->second;
  assert(!entry.visibleScheduled);
  entry.visibleScheduled = true;
  engine.scheduleEvent(entry.visibleEvent, done.visibleTick);
}

void NVFSPath::handleVisible(uint64_t id) {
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
