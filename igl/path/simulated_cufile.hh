#pragma once

#include <cstddef>
#include <cstdint>

#include "igl/path/direct_gds_runtime_path.hh"
#include "igl/path/simulated_nvfs.hh"

namespace IGL {

class SimulatedCuFile {
 public:
  struct FileHandle {
    FileHandle() = default;
    explicit FileHandle(int fd) : fd(fd) {}

    int fd = -1;
  };

  struct WaitResult {
    WaitResult() = default;
    WaitResult(bool ready,
               uint64_t requestId,
               uint64_t storageDoneTick,
               uint64_t gpuArrivedTick,
               uint64_t completeTick,
               uint64_t visibleTick)
        : ready(ready),
          requestId(requestId),
          storageDoneTick(storageDoneTick),
          gpuArrivedTick(gpuArrivedTick),
          completeTick(completeTick),
          visibleTick(visibleTick) {}

    bool ready = false;
    uint64_t requestId = 0;
    uint64_t storageDoneTick = 0;
    uint64_t gpuArrivedTick = 0;
    uint64_t completeTick = 0;
    uint64_t visibleTick = 0;
  };

  SimulatedCuFile(SimulatedNvfs &, DirectGdsRuntimePath &);

  SimulatedNvfs::ContextHandle driverOpen();
  void driverClose(SimulatedNvfs::ContextHandle &ctx);
  FileHandle handleRegister(const SimulatedNvfs::ContextHandle &ctx, int fd);
  void handleDeregister(const SimulatedNvfs::ContextHandle &ctx, FileHandle handle);
  void bufRegister(const SimulatedNvfs::ContextHandle &ctx, uint64_t gpuPtr,
                   uint64_t size);
  void bufDeregister(const SimulatedNvfs::ContextHandle &ctx, uint64_t gpuPtr);

  bool read(const SimulatedNvfs::ContextHandle &ctx, FileHandle handle,
            uint64_t requestId, uint64_t gpuPtr, uint64_t size,
            uint64_t fileOffset, uint64_t devPtrOffset, uint64_t submitTick);
  bool read(const SimulatedNvfs::ContextHandle &ctx, FileHandle handle,
            uint64_t requestId, uint64_t gpuPtr, uint64_t size,
            uint64_t fileOffset, uint64_t devPtrOffset, uint64_t submitTick,
            const SimulatedNvfs::LowerSubmitter &lowerSubmit);
  void notifyLowerCompletion(const SimulatedNvfs::ContextHandle &ctx,
                             uint64_t requestId, uint64_t completeTick);
  WaitResult wait(const SimulatedNvfs::ContextHandle &ctx);
  size_t outstandingCount(const SimulatedNvfs::ContextHandle &ctx) const;

 private:
  SimulatedNvfs &nvfs;
  DirectGdsRuntimePath &runtime;
};

}  // namespace IGL
