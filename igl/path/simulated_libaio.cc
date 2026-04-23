#include "igl/path/simulated_libaio.hh"

#include <cassert>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace IGL {

SimulatedLibaio::SimulatedLibaio(const CPUStagedParams &params,
                                 LowerSubmitObserver lowerSubmitObserver)
    : runtimePath(params),
      lowerSubmitObserver(std::move(lowerSubmitObserver)) {}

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
  const SimulatedKernelAioPath::LowerSubmitter noopLower =
      [](const SimulatedKernelAioPath::LowerSubmission &) {};
  const size_t submitted =
      submitReads(context, {ReadSubmission{requestId, size, submitTick}},
                  noopLower);
  assert(submitted == 1);
}

void SimulatedLibaio::submitRead(
    const ContextHandle &context,
    uint64_t requestId,
    uint64_t size,
    uint64_t submitTick,
    const SimulatedKernelAioPath::LowerSubmitter &lowerSubmit) {
  const size_t submitted =
      submitReads(context, {ReadSubmission{requestId, size, submitTick}},
                  lowerSubmit);
  assert(submitted == 1);
}

size_t SimulatedLibaio::submitReads(
    const ContextHandle &context,
    const std::vector<ReadSubmission> &submissions) {
  const SimulatedKernelAioPath::LowerSubmitter noopLower =
      [](const SimulatedKernelAioPath::LowerSubmission &) {};
  return submitReads(context, submissions, noopLower);
}

size_t SimulatedLibaio::submitReads(
    const ContextHandle &context,
    const std::vector<ReadSubmission> &submissions,
    const SimulatedKernelAioPath::LowerSubmitter &lowerSubmit) {
  if (!context.valid()) {
    throw std::invalid_argument("invalid io_context_t");
  }

  if (submissions.empty()) {
    return 0;
  }

  auto &state = lookupContext(context);
  std::unordered_set<uint64_t> batchIds;
  std::vector<SimulatedKernelAioPath::Submission> kernelSubmissions;
  kernelSubmissions.reserve(submissions.size());

  for (const auto &submission : submissions) {
    if (state.requests.count(submission.requestId) != 0 ||
        !batchIds.emplace(submission.requestId).second) {
      throw std::invalid_argument("duplicate requestId in batch submit");
    }
    kernelSubmissions.push_back(
      SimulatedKernelAioPath::Submission{submission.requestId,
                                           submission.submitTick});
  }

  const auto wrappedLowerSubmit = [this, &lowerSubmit](
                                      const SimulatedKernelAioPath::LowerSubmission
                                          &submission) {
    if (lowerSubmitObserver.onEnter) {
      lowerSubmitObserver.onEnter(submission.requestId);
    }
    try {
      lowerSubmit(submission);
    } catch (...) {
      if (lowerSubmitObserver.onExit) {
        lowerSubmitObserver.onExit(submission.requestId);
      }
      throw;
    }
    if (lowerSubmitObserver.onExit) {
      lowerSubmitObserver.onExit(submission.requestId);
    }
  };

  const size_t submitted =
      kernelPath.submitBatch(state.kernelCtx, kernelSubmissions,
                             wrappedLowerSubmit);
  for (size_t idx = 0; idx < submitted; ++idx) {
    const auto &submission = submissions[idx];
    auto inserted = state.requests.emplace(
        submission.requestId,
        RequestState{submission.size, submission.submitTick});
    assert(inserted.second);
  }

  return submitted;
}

void SimulatedLibaio::notifyLowerCompletion(const ContextHandle &context,
                                            uint64_t requestId,
                                            uint64_t completeTick) {
  assert(context.valid());
  auto &state = lookupContext(context);
  kernelPath.complete(state.kernelCtx, requestId, completeTick);
}

std::vector<SimulatedLibaio::WaitResult> SimulatedLibaio::getEvents(
    const ContextHandle &context, size_t minNr, size_t nr) {
  return getEventsWithTimeout(context, minNr, nr, true).events;
}

SimulatedLibaio::GetEventsResult SimulatedLibaio::getEventsWithTimeout(
    const ContextHandle &context, size_t minNr, size_t nr, bool timeoutExpired) {
  assert(context.valid());
  auto &state = lookupContext(context);
  auto kernelResult =
      kernelPath.getEventsWithTimeout(state.kernelCtx, minNr, nr, timeoutExpired);
  GetEventsResult result;
  result.timedOut = kernelResult.timedOut;
  result.wouldBlock = kernelResult.wouldBlock;
  if (kernelResult.events.empty()) {
    return result;
  }

  result.events.reserve(kernelResult.events.size());
  size_t processed = 0;
  try {
    for (; processed < kernelResult.events.size(); ++processed) {
      const auto &event = kernelResult.events[processed];
      auto requestIter = state.requests.find(event.requestId);
      assert(requestIter != state.requests.end());

      const auto runtimeResult = runtimePath.onKernelReapedCompletion(
          event.completeTick, requestIter->second.size);
      state.requests.erase(requestIter);
      result.events.push_back(WaitResult{
          true, event.requestId, runtimeResult.storageDoneTick,
          runtimeResult.gpuArrivedTick, runtimeResult.visibleTick});
    }
  } catch (...) {
    for (size_t idx = kernelResult.events.size(); idx > processed; --idx) {
      kernelPath.requeueFront(state.kernelCtx, kernelResult.events[idx - 1]);
    }
    throw;
  }

  return result;
}

SimulatedLibaio::WaitResult SimulatedLibaio::wait(const ContextHandle &context) {
  auto result = getEvents(context, 1, 1);
  if (result.empty()) {
    return WaitResult{};
  }
  return result.front();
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
