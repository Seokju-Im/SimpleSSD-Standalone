#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <unordered_map>

namespace IGL {

class SimulatedKernelAioPath {
 public:
  struct Completion {
    uint64_t requestId;
    uint64_t submitTick;
    uint64_t completeTick;
  };

  class Context {
   public:
    explicit Context(size_t maxEvents) : maxEvents(maxEvents) {}

    size_t maxEvents;

    size_t outstandingCount() const { return outstanding.size(); }
    size_t completedCount() const { return completed.size(); }

   private:
    friend class SimulatedKernelAioPath;

    std::unordered_map<uint64_t, Completion> outstanding;
    std::deque<Completion> completed;
  };
};

}  // namespace IGL
