#include "igl/path/simulated_kernel_aio_path.hh"

#include <cstdlib>
#include <cassert>
#include <stdexcept>
#include <unordered_set>

namespace IGL {

void SimulatedKernelAioPath::submit(Context &ctx, uint64_t requestId,
                                    uint64_t submitTick) {
  if (occupiedCount(ctx) >= ctx.maxEventsValue) {
    std::abort();
  }

  Completion completion{requestId, submitTick, 0};
  std::pair<std::unordered_map<uint64_t, Completion>::iterator, bool> inserted =
      ctx.outstanding.emplace(requestId, completion);
  if (!inserted.second) {
    std::abort();
  }
  assert(inserted.second);
}

size_t SimulatedKernelAioPath::submitBatch(
    Context &ctx, const std::vector<Submission> &submissions) {
  const LowerSubmitter noopLower = [](const LowerSubmission &) {};
  return submitBatch(ctx, submissions, noopLower);
}

size_t SimulatedKernelAioPath::submitBatch(
    Context &ctx,
    const std::vector<Submission> &submissions,
    const LowerSubmitter &lowerSubmit) {
  if (submissions.empty()) {
    return 0;
  }

  std::unordered_set<uint64_t> batchIds;
  for (const auto &submission : submissions) {
    if (ctx.outstanding.count(submission.requestId) != 0 ||
        !batchIds.emplace(submission.requestId).second) {
      throw std::invalid_argument("duplicate requestId in batch submit");
    }
  }

  const size_t usedSlots = occupiedCount(ctx);
  const size_t availableSlots =
      ctx.maxEventsValue > usedSlots ? ctx.maxEventsValue - usedSlots : 0;
  if (availableSlots == 0) {
    throw std::runtime_error("insufficient resources for batch submit");
  }

  const size_t submitCount =
      submissions.size() < availableSlots ? submissions.size() : availableSlots;
  std::vector<uint64_t> insertedRequestIds;
  insertedRequestIds.reserve(submitCount);

  try {
    for (size_t idx = 0; idx < submitCount; ++idx) {
      const auto &submission = submissions[idx];
      Completion completion{submission.requestId, submission.submitTick, 0};
      auto inserted = ctx.outstanding.emplace(submission.requestId, completion);
      assert(inserted.second);
      insertedRequestIds.push_back(submission.requestId);
      lowerSubmit(LowerSubmission{submission.requestId, submission.submitTick});
    }
  } catch (...) {
    for (uint64_t requestId : insertedRequestIds) {
      ctx.outstanding.erase(requestId);
    }
    throw;
  }

  return submitCount;
}

size_t SimulatedKernelAioPath::occupiedCount(const Context &ctx) const {
  return ctx.outstanding.size() + ctx.completed.size();
}

void SimulatedKernelAioPath::complete(Context &ctx, uint64_t requestId,
                                      uint64_t completeTick) {
  std::unordered_map<uint64_t, Completion>::iterator iter =
      ctx.outstanding.find(requestId);
  if (iter == ctx.outstanding.end()) {
    std::abort();
  }
  assert(iter != ctx.outstanding.end());

  iter->second.completeTick = completeTick;
  ctx.completed.push_back(iter->second);
  ctx.outstanding.erase(iter);
}

std::vector<SimulatedKernelAioPath::Completion>
SimulatedKernelAioPath::getEvents(Context &ctx, size_t minNr, size_t nr) {
  return getEventsWithTimeout(ctx, minNr, nr, true).events;
}

SimulatedKernelAioPath::GetEventsResult
SimulatedKernelAioPath::getEventsWithTimeout(Context &ctx,
                                             size_t minNr,
                                             size_t nr,
                                             bool timeoutExpired) {
  GetEventsResult result;

  if (ctx.completed.size() < minNr) {
    if (!timeoutExpired) {
      result.wouldBlock = true;
      return result;
    }
    result.timedOut = true;
  }

  while (!ctx.completed.empty() && result.events.size() < nr) {
    result.events.push_back(ctx.completed.front());
    ctx.completed.pop_front();
  }

  return result;
}

void SimulatedKernelAioPath::requeueFront(Context &ctx,
                                          const Completion &completion) {
  ctx.completed.push_front(completion);
}

}  // namespace IGL
