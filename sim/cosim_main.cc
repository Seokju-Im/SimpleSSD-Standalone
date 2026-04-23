#include <cstdlib>
#include <iostream>
#include <memory>

#include "cosim/integration/accel_sim_data_port.h"
#include "accel-sim-framework/gpu-simulator/accel-sim.h"
#include "sim/standalone_runner.hh"

namespace {

const char kSkipFinalCpuPowerStatsEnv[] =
    "SIMPLESSD_COSIM_SKIP_FINAL_CPU_POWER_STATS";

const char *PathClassName(CouplingPathClass path_class) {
  switch (path_class) {
    case CouplingPathClass::DirectGds:
      return "DirectGds";
    case CouplingPathClass::CpuStaged:
      return "CpuStaged";
    case CouplingPathClass::ReferenceBounce:
      return "ReferenceBounce";
    case CouplingPathClass::Unsupported:
      return "Unsupported";
  }

  return "Unsupported";
}

CouplingPathClass AdaptPathClass(IGL::PathClass path_class) {
  switch (path_class) {
    case IGL::PathClass::CpuStagedAio:
      return CouplingPathClass::CpuStaged;
    case IGL::PathClass::DirectGds:
      return CouplingPathClass::DirectGds;
  }

  return CouplingPathClass::Unsupported;
}

IGL::PathVisibilitySink MakeDataIngressSink(AccelSimDataPort *data_port) {
  return [data_port](const IGL::PathVisibilityResult &result) {
    InjectedTransfer transfer;
    transfer.req_id = result.requestId;
    transfer.gpu_va = 0;
    transfer.size = 0;
    transfer.tick = result.gpuArrivedTick;
    transfer.path_class = AdaptPathClass(result.pathClass);

    data_port->InjectMemcpyToGpu(transfer);
    std::cerr << "cosim: injected transfer req=" << transfer.req_id
              << " tick=" << transfer.tick
              << " path=" << PathClassName(transfer.path_class) << std::endl;
  };
}

}  // namespace

int main(int argc, char *argv[]) {
  if (argc != 6) {
    std::cerr << " Invalid number of argument!" << std::endl;
    std::cerr << "  Usage: cosim_main <Simulation configuration file> "
                 "<SimpleSSD configuration file> <Accel-Sim config> "
                 "<Accel-Sim trace path> <Output directory>"
              << std::endl;
    return 1;
  }

  setenv(kSkipFinalCpuPowerStatsEnv, "1", 1);

  auto data_port = MakeRealAccelSimDataPort(argv[3], argv[4]);

  StandaloneRunOptions options;
  options.sim_config_path = argv[1];
  options.simplessd_config_path = argv[2];
  options.output_dir = argv[5];
  options.visibility_sink = MakeDataIngressSink(data_port.get());

  int rc = RunStandaloneWithOptions(options);
  unsetenv(kSkipFinalCpuPowerStatsEnv);
  return rc;
}
