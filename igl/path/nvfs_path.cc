#include "igl/path/nvfs_path.hh"

#include <cassert>
#include <limits>

namespace IGL {

NVFSPath::NVFSPath(Engine &e, BlockIOTarget &t)
    : engine(e),
      target(t),
      nvfs(),
      runtime(DirectGdsRuntimeParams{}),
      cufile(nvfs, runtime),
      context(cufile.driverOpen()),
      fileHandle(cufile.handleRegister(context, 0)) {
  cufile.bufRegister(context, 0, std::numeric_limits<uint64_t>::max());
}

NVFSPath::~NVFSPath() {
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

  entry.wrapped = bio;
  entry.originalCallback = bio.callback;
  entry.wrapped.callback = [this](uint64_t id) { handleCompletion(id); };

  const uint64_t requestId = bio.id;
  auto inserted = byRequestId.emplace(requestId, entryIter);
  assert(inserted.second);

  const bool submitted = cufile.read(context, fileHandle, requestId, 0,
                                     entry.wrapped.length, 0, 0,
                                     engine.getCurrentTick());
  assert(submitted);

  entry.visibleEvent = engine.allocateEvent(
      [this, requestId](uint64_t) { handleVisible(requestId); });

  target.submitIO(entry.wrapped);
}

void NVFSPath::printStats(std::ostream &out) {
  target.printStats(out);
}

void NVFSPath::handleCompletion(uint64_t id) {
  cufile.notifyLowerCompletion(context, id, engine.getCurrentTick());

  auto done = cufile.wait(context);
  assert(done.ready);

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
