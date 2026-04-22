#pragma once

#include <string>

#include "igl/path/path_visibility_result.hh"

struct StandaloneRunOptions {
  std::string sim_config_path;
  std::string simplessd_config_path;
  std::string output_dir;
  IGL::PathVisibilitySink visibility_sink;
  bool skip_final_cpu_power_stats = false;
};

int RunStandaloneWithOptions(const StandaloneRunOptions &options);
