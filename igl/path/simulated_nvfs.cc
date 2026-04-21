#include "igl/path/simulated_nvfs.hh"

#include <algorithm>
#include <stdexcept>

namespace IGL {

SimulatedNvfs::ContextHandle SimulatedNvfs::driverOpen() {
  const uint64_t id = nextContextId++;
  auto state = std::make_shared<ContextHandle::State>(id);
  activeContexts.emplace(id, state);
  contexts.emplace(id, ContextState{});
  return ContextHandle(state);
}

void SimulatedNvfs::driverClose(ContextHandle &ctx) {
  if (!ctx.valid()) {
    return;
  }

  const uint64_t id = ctx.state->id;
  contexts.erase(id);

  auto activeIter = activeContexts.find(id);
  if (activeIter != activeContexts.end()) {
    activeIter->second->alive = false;
    activeContexts.erase(activeIter);
  } else {
    ctx.state->alive = false;
  }

  ctx.state.reset();
}

void SimulatedNvfs::registerFile(const ContextHandle &ctx, int fd) {
  lookupContext(ctx).registeredFiles.insert(fd);
}

void SimulatedNvfs::registerBuffer(const ContextHandle &ctx,
                                   uint64_t gpuPtr,
                                   uint64_t size) {
  auto &state = lookupContext(ctx);
  const auto duplicate = std::find_if(
      state.registeredBuffers.begin(), state.registeredBuffers.end(),
      [gpuPtr](const BufferRegistration &buffer) {
        return buffer.gpuPtr == gpuPtr;
      });
  if (duplicate != state.registeredBuffers.end()) {
    throw std::invalid_argument("duplicate gpu buffer");
  }

  state.registeredBuffers.push_back(BufferRegistration{gpuPtr, size});
}

void SimulatedNvfs::deregisterFile(const ContextHandle &ctx, int fd) {
  auto &state = lookupContext(ctx);
  const auto removed = state.registeredFiles.erase(fd);
  if (removed == 0) {
    throw std::invalid_argument("unregistered file handle");
  }
}

void SimulatedNvfs::deregisterBuffer(const ContextHandle &ctx,
                                     uint64_t gpuPtr) {
  auto &state = lookupContext(ctx);
  const auto originalSize = state.registeredBuffers.size();
  state.registeredBuffers.erase(
      std::remove_if(state.registeredBuffers.begin(),
                     state.registeredBuffers.end(),
                     [gpuPtr](const BufferRegistration &buffer) {
                       return buffer.gpuPtr == gpuPtr;
                     }),
      state.registeredBuffers.end());
  if (state.registeredBuffers.size() == originalSize) {
    throw std::invalid_argument("unregistered gpu buffer");
  }
}

bool SimulatedNvfs::submitDirectRead(const ContextHandle &ctx,
                                     uint64_t requestId,
                                     int fd,
                                     uint64_t gpuPtr,
                                     uint64_t size,
                                     uint64_t submitTick) {
  auto &state = lookupContext(ctx);
  if (!state.registeredFiles.count(fd)) {
    throw std::invalid_argument("unregistered file handle");
  }
  const auto bufferIter = std::find_if(
      state.registeredBuffers.begin(), state.registeredBuffers.end(),
      [gpuPtr, size](const BufferRegistration &buffer) {
        if (gpuPtr < buffer.gpuPtr) {
          return false;
        }

        const uint64_t offset = gpuPtr - buffer.gpuPtr;
        return offset <= buffer.size && size <= buffer.size - offset;
      });
  if (bufferIter == state.registeredBuffers.end()) {
    throw std::invalid_argument("unregistered gpu buffer");
  }
  if (state.outstanding.count(requestId) != 0) {
    throw std::invalid_argument("duplicate requestId");
  }

  state.outstanding.emplace(requestId,
                            RequestState{fd, gpuPtr, size, submitTick});
  return true;
}

void SimulatedNvfs::notifyLowerCompletion(const ContextHandle &ctx,
                                          uint64_t requestId,
                                          uint64_t completeTick) {
  auto &state = lookupContext(ctx);
  auto iter = state.outstanding.find(requestId);
  if (iter == state.outstanding.end()) {
    throw std::invalid_argument("unknown requestId");
  }

  state.completed.push_back(
      Completion{requestId, iter->second.submitTick, completeTick});
  state.outstanding.erase(iter);
}

void SimulatedNvfs::restoreCompleted(const ContextHandle &ctx,
                                     Completion completion) {
  auto &state = lookupContext(ctx);
  state.completed.push_front(completion);
}

std::vector<SimulatedNvfs::Completion> SimulatedNvfs::getCompleted(
    const ContextHandle &ctx, size_t minNr, size_t nr) {
  auto &state = lookupContext(ctx);
  if (state.completed.size() < minNr) {
    return std::vector<Completion>();
  }

  std::vector<Completion> completed;
  while (!state.completed.empty() && completed.size() < nr) {
    completed.push_back(state.completed.front());
    state.completed.pop_front();
  }
  return completed;
}

size_t SimulatedNvfs::activeContextCount() const { return contexts.size(); }

size_t SimulatedNvfs::outstandingCount(const ContextHandle &ctx) const {
  return lookupContext(ctx).outstanding.size();
}

size_t SimulatedNvfs::completedCount(const ContextHandle &ctx) const {
  return lookupContext(ctx).completed.size();
}

SimulatedNvfs::ContextState &SimulatedNvfs::lookupContext(
    const ContextHandle &ctx) {
  if (!ctx.valid()) {
    throw std::invalid_argument("invalid nvfs context");
  }

  auto iter = contexts.find(ctx.state->id);
  if (iter == contexts.end()) {
    throw std::invalid_argument("invalid nvfs context");
  }
  return iter->second;
}

const SimulatedNvfs::ContextState &SimulatedNvfs::lookupContext(
    const ContextHandle &ctx) const {
  if (!ctx.valid()) {
    throw std::invalid_argument("invalid nvfs context");
  }

  auto iter = contexts.find(ctx.state->id);
  if (iter == contexts.end()) {
    throw std::invalid_argument("invalid nvfs context");
  }
  return iter->second;
}

}  // namespace IGL
