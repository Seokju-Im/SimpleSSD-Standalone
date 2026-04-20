#pragma once

#include <cstdint>

namespace IGL {

class SimulatedLibaio {
 public:
  class ContextHandle {
   public:
    explicit ContextHandle(uint64_t id = 0) : id(id) {}

    bool valid() const { return id != 0; }

   private:
    friend class SimulatedLibaio;

    uint64_t id;
  };

  ContextHandle ioSetup(uint32_t entries) {
    (void)entries;
    return ContextHandle(nextContextId++);
  }

  void ioDestroy(ContextHandle context) { (void)context; }

 private:
  uint64_t nextContextId = 1;
};

}  // namespace IGL
