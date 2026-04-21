#include <cassert>
#include <stdexcept>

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

void runSimulatedCuFileTests() {
  using namespace IGL;

  DirectGdsRuntimeParams params;
  params.directTailNs = 500;

  SimulatedNvfs nvfs;
  DirectGdsRuntimePath runtime(params);
  SimulatedCuFile cufile(nvfs, runtime);

  auto ctx = cufile.driverOpen();
  auto handle = cufile.handleRegister(ctx, 11);
  cufile.bufRegister(ctx, 0x2000, 4096);

  auto submitted = cufile.read(ctx, handle, 7, 0x2000, 4096, 0, 0, 1000);
  assert(submitted);
  assert(cufile.outstandingCount(ctx) == 1);

  expectInvalidArgument([&] {
    (void)cufile.read(ctx, handle, 8, 0x2000, 4096, 1, 0, 1050);
  });

  cufile.notifyLowerCompletion(ctx, 7, 1500);
  auto done = cufile.wait(ctx);
  assert(done.ready);
  assert(done.requestId == 7);
  assert(done.completeTick == 1500);
  assert(done.visibleTick == 2000);

  bool threw = false;
  auto badHandle = cufile.handleRegister(ctx, 12);
  try {
    (void)cufile.read(ctx, badHandle, 8, 0x3000, 4096, 0, 0, 2000);
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  assert(threw);

  auto staleHandle = cufile.handleRegister(ctx, 13);
  cufile.bufRegister(ctx, 0x3000, 4096);
  assert(cufile.read(ctx, staleHandle, 9, 0x3000, 512, 0, 0, 2100));
  cufile.notifyLowerCompletion(ctx, 9, 2150);
  auto staleDone = cufile.wait(ctx);
  assert(staleDone.ready);
  cufile.handleDeregister(ctx, staleHandle);
  expectInvalidArgument([&] {
    (void)cufile.read(ctx, staleHandle, 10, 0x3000, 512, 0, 0, 2200);
  });

  auto staleBufferHandle = cufile.handleRegister(ctx, 14);
  cufile.bufRegister(ctx, 0x4000, 4096);
  cufile.bufDeregister(ctx, 0x4000);
  expectInvalidArgument([&] {
    (void)cufile.read(ctx, staleBufferHandle, 10, 0x4000, 512, 0, 0, 2200);
  });

  cufile.bufDeregister(ctx, 0x2000);
  cufile.handleDeregister(ctx, handle);
  cufile.driverClose(ctx);
}
