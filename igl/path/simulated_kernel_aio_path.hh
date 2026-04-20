#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <unordered_map>
#include <stdexcept>
#include <vector>

namespace IGL {

class SimulatedKernelAioPath {
 public:
  struct Submission {
    uint64_t requestId;
    uint64_t submitTick;
  };

  struct Completion {
    uint64_t requestId;
    uint64_t submitTick;
    uint64_t completeTick;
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
  void submitBatch(Context &ctx, const std::vector<Submission> &submissions);
  void complete(Context &ctx, uint64_t requestId, uint64_t completeTick);
  std::vector<Completion> getEvents(Context &ctx, size_t minNr, size_t nr);
  void requeueFront(Context &ctx, const Completion &completion);
};

}  // namespace IGL
