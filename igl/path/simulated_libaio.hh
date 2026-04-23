#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "igl/path/cpu_staged_runtime_path.hh"
#include "igl/path/simulated_kernel_aio_path.hh"

namespace IGL {

class SimulatedLibaio {
 public:
  struct LowerSubmitObserver {
    std::function<void(uint64_t)> onEnter;
    std::function<void(uint64_t)> onExit;
  };

  struct ReadSubmission {
    uint64_t requestId;
    uint64_t size;
    uint64_t submitTick;
  };

  struct WaitResult {
    WaitResult()
        : ready(false),
          requestId(0),
          storageDoneTick(0),
          gpuArrivedTick(0),
          visibleTick(0) {}
    WaitResult(bool ready,
               uint64_t requestId,
               uint64_t storageDoneTick,
               uint64_t gpuArrivedTick,
               uint64_t visibleTick)
        : ready(ready),
          requestId(requestId),
          storageDoneTick(storageDoneTick),
          gpuArrivedTick(gpuArrivedTick),
          visibleTick(visibleTick) {}

    bool ready;
    uint64_t requestId;
    uint64_t storageDoneTick;
    uint64_t gpuArrivedTick;
    uint64_t visibleTick;
  };

  struct GetEventsResult {
    std::vector<WaitResult> events;
    bool timedOut = false;
    bool wouldBlock = false;
  };

  class ContextHandle {
   public:
    ContextHandle() = default;

    bool valid() const { return state && state->alive; }

   private:
    friend class SimulatedLibaio;

    struct State {
      explicit State(uint64_t id) : id(id) {}

      uint64_t id;
      bool alive = true;
    };

    explicit ContextHandle(const std::shared_ptr<State> &state) : state(state) {}

    std::shared_ptr<State> state;
  };

  explicit SimulatedLibaio(const CPUStagedParams &params,
                           LowerSubmitObserver lowerSubmitObserver = {});

  ContextHandle ioSetup(uint32_t entries);
  void ioDestroy(ContextHandle &context);

  void submitRead(const ContextHandle &context,
                  uint64_t requestId,
                  uint64_t size,
                  uint64_t submitTick);
  void submitRead(const ContextHandle &context,
                  uint64_t requestId,
                  uint64_t size,
                  uint64_t submitTick,
                  const SimulatedKernelAioPath::LowerSubmitter &lowerSubmit);
  size_t submitReads(const ContextHandle &context,
                     const std::vector<ReadSubmission> &submissions);
  size_t submitReads(const ContextHandle &context,
                     const std::vector<ReadSubmission> &submissions,
                     const SimulatedKernelAioPath::LowerSubmitter &lowerSubmit);
  void notifyLowerCompletion(const ContextHandle &context,
                             uint64_t requestId,
                             uint64_t completeTick);
  GetEventsResult getEventsWithTimeout(const ContextHandle &context,
                                       size_t minNr,
                                       size_t nr,
                                       bool timeoutExpired);
  std::vector<WaitResult> getEvents(const ContextHandle &context,
                                    size_t minNr,
                                    size_t nr);
  WaitResult wait(const ContextHandle &context);

  size_t outstandingCount(const ContextHandle &context) const;
  size_t completedCount(const ContextHandle &context) const;
  size_t activeContextCount() const { return activeContexts.size(); }

 private:
  struct RequestState {
    RequestState() : size(0), submitTick(0) {}
    RequestState(uint64_t size, uint64_t submitTick)
        : size(size), submitTick(submitTick) {}

    uint64_t size;
    uint64_t submitTick;
  };

  struct ContextState {
    explicit ContextState(uint32_t entries) : kernelCtx(entries) {}

    SimulatedKernelAioPath::Context kernelCtx;
    std::unordered_map<uint64_t, RequestState> requests;
  };

  ContextState &lookupContext(const ContextHandle &context);
  const ContextState &lookupContext(const ContextHandle &context) const;

  uint64_t nextContextId = 1;
  SimulatedKernelAioPath kernelPath;
  CPUStagedRuntimePath runtimePath;
  LowerSubmitObserver lowerSubmitObserver;
  std::unordered_map<uint64_t, ContextState> contexts;
  std::unordered_map<uint64_t, std::shared_ptr<ContextHandle::State>>
      activeContexts;
};

}  // namespace IGL
