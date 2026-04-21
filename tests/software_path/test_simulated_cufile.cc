#include <cassert>
#include <stdexcept>

#include "igl/path/direct_gds_runtime_path.hh"
#include "igl/path/simulated_cufile.hh"
#include "igl/path/simulated_nvfs.hh"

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

  cufile.bufDeregister(ctx, 0x2000);
  cufile.handleDeregister(ctx, handle);
  cufile.driverClose(ctx);
}
