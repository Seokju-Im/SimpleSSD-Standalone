#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>

namespace IGL {

class SimulatedLibaio {
 public:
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

  ContextHandle ioSetup(uint32_t entries) {
    (void)entries;
    auto state = std::make_shared<ContextHandle::State>(nextContextId++);
    activeContexts.emplace(state->id, state);
    return ContextHandle(state);
  }

  void ioDestroy(ContextHandle &context) {
    if (!context.state) {
      return;
    }

    auto iter = activeContexts.find(context.state->id);
    if (iter != activeContexts.end()) {
      iter->second->alive = false;
      activeContexts.erase(iter);
    } else {
      context.state->alive = false;
    }

    context.state.reset();
  }

  size_t activeContextCount() const { return activeContexts.size(); }

 private:
  uint64_t nextContextId = 1;
  std::unordered_map<uint64_t, std::shared_ptr<ContextHandle::State>>
      activeContexts;
};

}  // namespace IGL
