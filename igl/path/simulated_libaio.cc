#include "igl/path/simulated_libaio.hh"

#include <cassert>
#include <utility>

namespace IGL {

SimulatedLibaio::SimulatedLibaio(const CPUStagedParams &params)
    : runtimePath(params) {}

SimulatedLibaio::ContextHandle SimulatedLibaio::ioSetup(uint32_t entries) {
  auto state = std::make_shared<ContextHandle::State>(nextContextId++);
  activeContexts.emplace(state->id, state);
  contexts.emplace(state->id, ContextState(entries));
  return ContextHandle(state);
}

void SimulatedLibaio::ioDestroy(ContextHandle &context) {
  if (!context.state) {
    return;
  }

  const uint64_t id = context.state->id;
  auto activeIter = activeContexts.find(id);
  if (activeIter != activeContexts.end()) {
    activeIter->second->alive = false;
    activeContexts.erase(activeIter);
  } else {
    context.state->alive = false;
  }

  contexts.erase(id);
  context.state.reset();
}

void SimulatedLibaio::submitRead(const ContextHandle &context,
                                 uint64_t requestId,
                                 uint64_t size,
                                 uint64_t submitTick) {
  assert(context.valid());
  auto &state = lookupContext(context);
  auto inserted = state.requests.emplace(requestId, RequestState{size, submitTick});
  assert(inserted.second);
  kernelPath.submit(state.kernelCtx, requestId, submitTick);
}

void SimulatedLibaio::notifyLowerCompletion(const ContextHandle &context,
                                            uint64_t requestId,
                                            uint64_t completeTick) {
  assert(context.valid());
  auto &state = lookupContext(context);
  kernelPath.complete(state.kernelCtx, requestId, completeTick);
}

SimulatedLibaio::WaitResult SimulatedLibaio::wait(const ContextHandle &context) {
  assert(context.valid());
  auto &state = lookupContext(context);
  auto events = kernelPath.getEvents(state.kernelCtx, 1, 1);
  if (events.empty()) {
    return WaitResult{};
  }

  const auto &event = events.front();
  auto requestIter = state.requests.find(event.requestId);
  assert(requestIter != state.requests.end());

  uint64_t visibleTick = 0;
  try {
    visibleTick = runtimePath.onKernelReapedCompletion(event.completeTick,
                                                       requestIter->second.size);
  } catch (...) {
    kernelPath.requeueFront(state.kernelCtx, event);
    throw;
  }
  state.requests.erase(requestIter);
  return WaitResult{true, event.requestId, visibleTick};
}

size_t SimulatedLibaio::outstandingCount(const ContextHandle &context) const {
  assert(context.valid());
  return lookupContext(context).kernelCtx.outstandingCount();
}

size_t SimulatedLibaio::completedCount(const ContextHandle &context) const {
  assert(context.valid());
  return lookupContext(context).kernelCtx.completedCount();
}

SimulatedLibaio::ContextState &SimulatedLibaio::lookupContext(
    const ContextHandle &context) {
  assert(context.state);
  return contexts.at(context.state->id);
}

const SimulatedLibaio::ContextState &SimulatedLibaio::lookupContext(
    const ContextHandle &context) const {
  assert(context.state);
  return contexts.at(context.state->id);
}

}  // namespace IGL
