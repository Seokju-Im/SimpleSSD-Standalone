#include <cassert>
#include <functional>
#include <limits>
#include <stdexcept>
#include <vector>

#include "igl/path/direct_gds_runtime_path.hh"
#include "igl/path/simulated_cufile.hh"
#include "igl/path/simulated_nvfs.hh"

template <typename Fn>
void expectInvalidArgument(Fn &&fn) {
  bool threw = false;
  try {
    fn();
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  assert(threw);
}

template <typename Fn>
void expectOverflowError(Fn &&fn) {
  bool threw = false;
  try {
    fn();
  } catch (const std::overflow_error &) {
    threw = true;
  }
  assert(threw);
}

class FakeLowerSubmitter {
 public:
  struct Emitted {
    uint64_t requestId;
    uint64_t offset;
    uint64_t size;
    std::function<void(uint64_t, uint64_t)> callback;
  };

  std::vector<Emitted> emitted;

  void operator()(const IGL::SimulatedNvfs::LowerReadRequest &request) {
    emitted.push_back(Emitted{request.requestId, request.fileOffset,
                              request.size, request.callback});
  }
};

class ThrowingLowerSubmitter {
 public:
  void operator()(const IGL::SimulatedNvfs::LowerReadRequest &) {
    throw std::runtime_error("lower submit failed");
  }
};

void runSimulatedCuFileTests() {
  using namespace IGL;

  DirectGdsRuntimeParams params;
  params.directTailNs = 500;

  SimulatedNvfs nvfs;
  DirectGdsRuntimePath runtime(params);
  SimulatedCuFile cufile(nvfs, runtime);
  FakeLowerSubmitter lower;

  auto ctx = cufile.driverOpen();
  auto handle = cufile.handleRegister(ctx, 11);
  cufile.bufRegister(ctx, 0x2000, 4096);
  cufile.bufRegister(ctx, 0x3000, 4096);

  auto submitted = cufile.read(ctx, handle, 7, 0x2000, 4096, 0, 0, 1000,
                               std::ref(lower));
  assert(submitted);
  assert(lower.emitted.size() == 1);
  assert(lower.emitted[0].requestId == 7);
  assert(lower.emitted[0].offset == 0);
  assert(lower.emitted[0].size == 4096);
  assert(cufile.outstandingCount(ctx) == 1);

  expectInvalidArgument([&] {
    (void)cufile.read(ctx, handle, 8, 0x2000, 4096, 1, 0, 1050);
  });
  expectInvalidArgument([&] {
    (void)cufile.read(ctx, handle, 8, 0x2000, 4096, 0, 1, 1050);
  });
  expectInvalidArgument([&] {
    cufile.bufRegister(ctx, 0x2400, 0);
  });
  expectInvalidArgument([&] {
    cufile.bufRegister(ctx, 0x2800, 4096);
  });

  lower.emitted[0].callback(7, 1500);
  auto done = cufile.wait(ctx);
  assert(done.ready);
  assert(done.requestId == 7);
  assert(done.storageDoneTick == 1500);
  assert(done.gpuArrivedTick == 1500);
  assert(done.completeTick == 1500);
  assert(done.visibleTick == 2000);

  assert(cufile.read(ctx, handle, 8, 0x3000, 512, 0, 0, 2000,
                     std::ref(lower)));
  lower.emitted.back().callback(8, 2300);
  auto mappedDone = cufile.wait(ctx);
  assert(mappedDone.ready);
  assert(mappedDone.requestId == 8);
  assert(mappedDone.storageDoneTick == 2300);
  assert(mappedDone.gpuArrivedTick == 2300);
  assert(mappedDone.completeTick == 2300);
  assert(mappedDone.visibleTick == 2800);

  bool threw = false;
  auto badHandle = cufile.handleRegister(ctx, 12);
  try {
    (void)cufile.read(ctx, badHandle, 8, 0x5000, 4096, 0, 0, 2000);
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  assert(threw);
  cufile.handleDeregister(ctx, badHandle);

  ThrowingLowerSubmitter throwingLower;
  const size_t outstandingBeforeThrow = cufile.outstandingCount(ctx);
  bool threwLower = false;
  try {
    (void)cufile.read(ctx, handle, 13, 0x3000, 256, 0, 0, 2100,
                      std::ref(throwingLower));
  } catch (const std::runtime_error &) {
    threwLower = true;
  }
  assert(threwLower);
  assert(cufile.outstandingCount(ctx) == outstandingBeforeThrow);
  assert(cufile.read(ctx, handle, 13, 0x3000, 256, 0, 0, 2200,
                     std::ref(lower)));
  assert(cufile.outstandingCount(ctx) == outstandingBeforeThrow + 1);
  lower.emitted.back().callback(13, 2600);
  auto recovered = cufile.wait(ctx);
  assert(recovered.ready);
  assert(recovered.requestId == 13);
  assert(recovered.storageDoneTick == 2600);
  assert(recovered.gpuArrivedTick == 2600);
  assert(recovered.completeTick == 2600);
  assert(recovered.visibleTick == 3100);

  auto staleHandle = cufile.handleRegister(ctx, 13);
  assert(cufile.read(ctx, staleHandle, 9, 0x3000, 512, 0, 0, 2300,
                     std::ref(lower)));
  lower.emitted.back().callback(9, 2150);
  auto staleDone = cufile.wait(ctx);
  assert(staleDone.ready);
  cufile.handleDeregister(ctx, staleHandle);
  expectInvalidArgument([&] {
    (void)cufile.read(ctx, staleHandle, 10, 0x3000, 512, 0, 0, 2200);
  });

  auto staleBufferHandle = cufile.handleRegister(ctx, 14);
  cufile.bufRegister(ctx, 0x4000, 4096);
  assert(cufile.read(ctx, staleBufferHandle, 11, 0x4000, 512, 0, 0, 2200,
                     std::ref(lower)));
  lower.emitted.back().callback(11, 2250);
  auto bufferDone = cufile.wait(ctx);
  assert(bufferDone.ready);
  cufile.bufDeregister(ctx, 0x4000);
  expectInvalidArgument([&] {
    (void)cufile.read(ctx, staleBufferHandle, 12, 0x4000, 512, 0, 0, 2300);
  });
  cufile.handleDeregister(ctx, staleBufferHandle);
  cufile.bufDeregister(ctx, 0x3000);

  DirectGdsRuntimeParams rollbackParams;
  rollbackParams.directTailNs = 1;
  DirectGdsRuntimePath rollbackRuntime(rollbackParams);
  SimulatedCuFile rollbackCuFile(nvfs, rollbackRuntime);

  auto rollbackCtx = rollbackCuFile.driverOpen();
  auto rollbackHandle = rollbackCuFile.handleRegister(rollbackCtx, 21);
  rollbackCuFile.bufRegister(rollbackCtx, 0x5000, 4096);
  assert(rollbackCuFile.read(rollbackCtx, rollbackHandle, 100, 0x5000, 256, 0,
                             0, 3000, std::ref(lower)));
  lower.emitted.back().callback(100, std::numeric_limits<uint64_t>::max());
  expectOverflowError([&] {
    (void)rollbackCuFile.wait(rollbackCtx);
  });
  assert(nvfs.completedCount(rollbackCtx) == 1);

  auto safeCtx = rollbackCuFile.driverOpen();
  auto safeHandle = rollbackCuFile.handleRegister(safeCtx, 22);
  rollbackCuFile.bufRegister(safeCtx, 0x6000, 4096);
  assert(rollbackCuFile.read(safeCtx, safeHandle, 101, 0x6000, 256, 0, 0,
                             4000, std::ref(lower)));
  lower.emitted.back().callback(101, 4001);
  auto safeDone = rollbackCuFile.wait(safeCtx);
  assert(safeDone.ready);
  assert(safeDone.requestId == 101);
  assert(safeDone.storageDoneTick == 4001);
  assert(safeDone.gpuArrivedTick == 4001);
  assert(safeDone.completeTick == 4001);
  assert(safeDone.visibleTick == 4002);

  rollbackCuFile.bufDeregister(rollbackCtx, 0x5000);
  rollbackCuFile.handleDeregister(rollbackCtx, rollbackHandle);
  rollbackCuFile.driverClose(rollbackCtx);
  rollbackCuFile.bufDeregister(safeCtx, 0x6000);
  rollbackCuFile.handleDeregister(safeCtx, safeHandle);
  rollbackCuFile.driverClose(safeCtx);

  cufile.bufDeregister(ctx, 0x2000);
  cufile.handleDeregister(ctx, handle);
  cufile.driverClose(ctx);
}
