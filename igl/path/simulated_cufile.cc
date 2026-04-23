#include "igl/path/simulated_cufile.hh"

#include <stdexcept>

namespace IGL {

SimulatedCuFile::SimulatedCuFile(SimulatedNvfs &nvfs,
                                 DirectGdsRuntimePath &runtime)
    : nvfs(nvfs), runtime(runtime) {}

SimulatedNvfs::ContextHandle SimulatedCuFile::driverOpen() {
  return nvfs.driverOpen();
}

void SimulatedCuFile::driverClose(SimulatedNvfs::ContextHandle &ctx) {
  nvfs.driverClose(ctx);
}

SimulatedCuFile::FileHandle SimulatedCuFile::handleRegister(
    const SimulatedNvfs::ContextHandle &ctx, int fd) {
  nvfs.registerFile(ctx, fd);
  return FileHandle{fd};
}

void SimulatedCuFile::handleDeregister(const SimulatedNvfs::ContextHandle &ctx,
                                       FileHandle handle) {
  if (handle.fd < 0) {
    throw std::invalid_argument("invalid file handle");
  }

  nvfs.deregisterFile(ctx, handle.fd);
}

void SimulatedCuFile::bufRegister(const SimulatedNvfs::ContextHandle &ctx,
                                  uint64_t gpuPtr,
                                  uint64_t size) {
  nvfs.registerBuffer(ctx, gpuPtr, size);
}

void SimulatedCuFile::bufDeregister(const SimulatedNvfs::ContextHandle &ctx,
                                    uint64_t gpuPtr) {
  nvfs.deregisterBuffer(ctx, gpuPtr);
}

bool SimulatedCuFile::read(const SimulatedNvfs::ContextHandle &ctx,
                           FileHandle handle,
                           uint64_t requestId,
                           uint64_t gpuPtr,
                           uint64_t size,
                           uint64_t fileOffset,
                           uint64_t devPtrOffset,
                           uint64_t submitTick) {
  if (handle.fd < 0) {
    throw std::invalid_argument("invalid file handle");
  }
  if (fileOffset != 0 || devPtrOffset != 0) {
    throw std::invalid_argument("offsets are not supported");
  }

  return nvfs.submitDirectRead(ctx, requestId, handle.fd, gpuPtr, size,
                               submitTick);
}

bool SimulatedCuFile::read(const SimulatedNvfs::ContextHandle &ctx,
                           FileHandle handle,
                           uint64_t requestId,
                           uint64_t gpuPtr,
                           uint64_t size,
                           uint64_t fileOffset,
                           uint64_t devPtrOffset,
                           uint64_t submitTick,
                           const SimulatedNvfs::LowerSubmitter &lowerSubmit) {
  if (handle.fd < 0) {
    throw std::invalid_argument("invalid file handle");
  }
  if (fileOffset != 0 || devPtrOffset != 0) {
    throw std::invalid_argument("offsets are not supported");
  }

  return nvfs.submitDirectRead(ctx, requestId, handle.fd, gpuPtr, size,
                               fileOffset, submitTick, lowerSubmit);
}

void SimulatedCuFile::notifyLowerCompletion(const SimulatedNvfs::ContextHandle &ctx,
                                            uint64_t requestId,
                                            uint64_t completeTick) {
  nvfs.notifyLowerCompletion(ctx, requestId, completeTick);
}

SimulatedCuFile::WaitResult SimulatedCuFile::wait(
    const SimulatedNvfs::ContextHandle &ctx) {
  auto completions = nvfs.getCompleted(ctx, 1, 1);
  if (completions.empty()) {
    return WaitResult{};
  }

  try {
    auto visible =
        runtime.onKernelCompletion(completions[0].requestId,
                                   completions[0].completeTick);
    return WaitResult{true, visible.requestId, visible.storageDoneTick,
                      visible.gpuArrivedTick, visible.completeTick,
                      visible.visibleTick};
  } catch (...) {
    nvfs.restoreCompleted(ctx, completions[0]);
    throw;
  }
}

size_t SimulatedCuFile::outstandingCount(const SimulatedNvfs::ContextHandle &ctx) const {
  return nvfs.outstandingCount(ctx);
}

}  // namespace IGL
