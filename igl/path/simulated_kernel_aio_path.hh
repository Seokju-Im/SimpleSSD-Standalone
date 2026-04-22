#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <deque>
#include <unordered_map>
#include <vector>

namespace IGL {

class SimulatedKernelAioPath {
 public:
  struct Submission {
    uint64_t requestId;
    uint64_t submitTick;
  };

  struct LowerSubmission {
    uint64_t requestId;
    uint64_t submitTick;
  };

  using LowerSubmitter = std::function<void(const LowerSubmission &)>;

  struct Completion {
    uint64_t requestId;
    uint64_t submitTick;
    uint64_t completeTick;
  };

  struct GetEventsResult {
    std::vector<Completion> events;
    bool timedOut = false;
    bool wouldBlock = false;
  };

  class Context {
   public:
    explicit Context(size_t maxEvents) : maxEventsValue(maxEvents) {}

    size_t maxEvents() const { return maxEventsValue; }
    size_t outstandingCount() const { return outstanding.size(); }
    size_t completedCount() const { return completed.size(); }

   private:
    friend class SimulatedKernelAioPath;

    size_t maxEventsValue;
    std::unordered_map<uint64_t, Completion> outstanding;
    std::deque<Completion> completed;
  };

  void submit(Context &ctx, uint64_t requestId, uint64_t submitTick);
  size_t submitBatch(Context &ctx, const std::vector<Submission> &submissions);
  size_t submitBatch(Context &ctx,
                     const std::vector<Submission> &submissions,
                     const LowerSubmitter &lowerSubmit);
  void complete(Context &ctx, uint64_t requestId, uint64_t completeTick);
  GetEventsResult getEventsWithTimeout(Context &ctx,
                                       size_t minNr,
                                       size_t nr,
                                       bool timeoutExpired);
  std::vector<Completion> getEvents(Context &ctx, size_t minNr, size_t nr);
  void requeueFront(Context &ctx, const Completion &completion);

 private:
  size_t occupiedCount(const Context &ctx) const;
};

}  // namespace IGL
