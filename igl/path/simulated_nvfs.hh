#pragma once

#include <deque>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <unordered_map>
#include <vector>

namespace IGL {

class SimulatedNvfs {
 public:
  class ContextHandle {
   public:
    ContextHandle() = default;

    bool valid() const { return state && state->alive; }

   private:
    friend class SimulatedNvfs;

    struct State {
      explicit State(size_t id) : id(id) {}

      size_t id;
      bool alive = true;
    };

    explicit ContextHandle(const std::shared_ptr<State> &state)
        : state(state) {}

    std::shared_ptr<State> state;
  };

  struct Completion {
    uint64_t requestId;
    uint64_t submitTick;
    uint64_t completeTick;
  };

  using LowerCompletion = std::function<void(uint64_t requestId,
                                             uint64_t completeTick)>;

  struct LowerReadRequest {
    uint64_t requestId;
    uint64_t fileOffset;
    uint64_t size;
    LowerCompletion callback;
  };

  using LowerSubmitter = std::function<void(const LowerReadRequest &)>;

  ContextHandle driverOpen();
  void driverClose(ContextHandle &ctx);

  void registerFile(const ContextHandle &ctx, int fd);
  void registerBuffer(const ContextHandle &ctx, uint64_t gpuPtr, uint64_t size);
  void deregisterFile(const ContextHandle &ctx, int fd);
  void deregisterBuffer(const ContextHandle &ctx, uint64_t gpuPtr);

  bool submitDirectRead(const ContextHandle &ctx,
                        uint64_t requestId,
                        int fd,
                        uint64_t gpuPtr,
                        uint64_t size,
                        uint64_t submitTick);
  bool submitDirectRead(const ContextHandle &ctx,
                        uint64_t requestId,
                        int fd,
                        uint64_t gpuPtr,
                        uint64_t size,
                        uint64_t fileOffset,
                        uint64_t submitTick,
                        const LowerSubmitter &lowerSubmit);
  void notifyLowerCompletion(const ContextHandle &ctx,
                             uint64_t requestId,
                             uint64_t completeTick);
  void restoreCompleted(const ContextHandle &ctx, Completion completion);
  std::vector<Completion> getCompleted(const ContextHandle &ctx,
                                       size_t minNr,
                                       size_t nr);

  size_t activeContextCount() const;
  size_t outstandingCount(const ContextHandle &ctx) const;
  size_t completedCount(const ContextHandle &ctx) const;

 private:
  struct RequestState {
    int fd;
    uint64_t gpuPtr;
    uint64_t size;
    uint64_t fileOffset;
    uint64_t submitTick;
  };

  struct BufferRegistration {
    uint64_t gpuPtr;
    uint64_t size;
  };

  struct ContextState {
    std::set<int> registeredFiles;
    std::vector<BufferRegistration> registeredBuffers;
    std::unordered_map<uint64_t, RequestState> outstanding;
    std::deque<Completion> completed;
  };

  ContextState &lookupContext(const ContextHandle &ctx);
  const ContextState &lookupContext(const ContextHandle &ctx) const;

  uint64_t nextContextId = 1;
  std::unordered_map<uint64_t, std::shared_ptr<ContextHandle::State>>
      activeContexts;
  std::unordered_map<uint64_t, ContextState> contexts;
};

}  // namespace IGL
