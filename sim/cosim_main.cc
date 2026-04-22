#include <cstddef>
#include <iostream>
#include <memory>

#include "integration/accel_sim_data_port.h"
#include "accel-sim-framework/gpu-simulator/accel-sim.h"
#include "sim/standalone_runner.hh"

namespace {

const char *PathClassName(GdsPathClass path_class) {
  switch (path_class) {
    case GdsPathClass::DirectGds:
      return "DirectGds";
    case GdsPathClass::CpuStaged:
      return "CpuStaged";
    case GdsPathClass::ReferenceBounce:
      return "ReferenceBounce";
    case GdsPathClass::Unsupported:
      return "Unsupported";
  }

  return "Unsupported";
}

GdsPathClass AdaptPathClass(IGL::PathClass path_class) {
  switch (path_class) {
    case IGL::PathClass::CpuStagedAio:
      return GdsPathClass::CpuStaged;
    case IGL::PathClass::DirectGds:
      return GdsPathClass::DirectGds;
  }

  return GdsPathClass::Unsupported;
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

accel_sim_framework::accel_sim_framework(std::string config_file,
                                         std::string trace_file) {
  (void)config_file;
  (void)trace_file;
}

void accel_sim_framework::inject_memcpy_to_gpu(size_t dst_start_addr,
                                               size_t count) {
  (void)dst_start_addr;
  (void)count;
}

trace_config::trace_config() {}

int main(int argc, char *argv[]) {
  if (argc != 6) {
    std::cerr << " Invalid number of argument!" << std::endl;
    std::cerr << "  Usage: cosim_main <Simulation configuration file> "
                 "<SimpleSSD configuration file> <Accel-Sim config> "
                 "<Accel-Sim trace path> <Output directory>"
              << std::endl;
    return 1;
  }

  auto data_port = MakeRealAccelSimDataPort(argv[3], argv[4]);

  StandaloneRunOptions options;
  options.sim_config_path = argv[1];
  options.simplessd_config_path = argv[2];
  options.output_dir = argv[5];
  options.visibility_sink = MakeDataIngressSink(data_port.get());

  return RunStandaloneWithOptions(options);
}
