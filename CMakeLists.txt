# Copyright (C) 2017 CAMELab
#
# This file is part of SimpleSSD.
#
# SimpleSSD is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# SimpleSSD is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with SimpleSSD.  If not, see <http://www.gnu.org/licenses/>.

# Set version and project name
cmake_minimum_required(VERSION 3.10)
project(simplessd-standalone)

enable_testing()

# Add options for debug build
option(DEBUG_BUILD "Build SimpleSSD-Standalone in debug mode." OFF)

# Set DRAMPower path
set(DRAMPOWER_SOURCE_DIR
  "${PROJECT_SOURCE_DIR}/lib/drampower/src"
  CACHE PATH
  ""
  FORCE
)

# Check SimpleSSD is valid
if (NOT EXISTS "${PROJECT_SOURCE_DIR}/simplessd/CMakeLists.txt")
  message(FATAL_ERROR "Failed to find SimpleSSD. \
Check you initialized submodules.")
endif ()

# Add subproject
add_subdirectory(${PROJECT_SOURCE_DIR}/simplessd
  ${CMAKE_BINARY_DIR}/simplessd
)

# Set include directories
include_directories(
  ${PROJECT_SOURCE_DIR}
  ${PROJECT_SOURCE_DIR}/simplessd
  ${DRAMPOWER_SOURCE_DIR}
)

# Platform specific settings
if (MSVC)
  add_definitions(-D_CRT_SECURE_NO_WARNINGS)
  add_compile_options(/wd4819)  # Surpress unicode warning
  add_compile_options(/wd4305)  # Surpress truncation warning
else ()
  if (DEBUG_BUILD)
    set(CMAKE_CXX_FLAGS
      "-O0 -g -rdynamic -pthread -Wall -Wextra -Werror ${CMAKE_CXX_FLAGS}")
  else ()
    set(CMAKE_CXX_FLAGS
      "-O2 -rdynamic -pthread -Wall -Wextra -Werror ${CMAKE_CXX_FLAGS}")
  endif ()

  if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    if (CMAKE_CXX_COMPILER_VERSION VERSION_LESS "4.9")
      message(FATAL_ERROR "GNU g++ < 4.9 does not support <regex>.\
Please update your compiler.")
    endif ()
  endif ()
endif ()

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Specify source files
set(SRC_BIL
  bil/entry.cc
  bil/noop_scheduler.cc
)
set(SRC_IGL_REQUEST
  igl/request/request_config.cc
  igl/request/request_generator.cc
)
set(SRC_IGL_PATH
  igl/path/aio_path.cc
  igl/path/block_io_target.cc
  igl/path/cpu_staged_model.cc
  igl/path/cpu_staged_runtime_path.cc
  igl/path/direct_gds_runtime_path.cc
  igl/path/simulated_cufile.cc
  igl/path/nvfs_path.cc
  igl/path/simulated_libaio.cc
  igl/path/simulated_kernel_aio_path.cc
  igl/path/simulated_nvfs.cc
)
set(SRC_IGL_TRACE
  igl/trace/trace_config.cc
  igl/trace/trace_replayer.cc
)
set(SRC_LIB_DRAMPOWER
  lib/drampower/src/CAHelpers.cc
  lib/drampower/src/CmdHandlers.cc
  lib/drampower/src/CmdScheduler.cc
  lib/drampower/src/CommandAnalysis.cc
  lib/drampower/src/MemArchitectureSpec.cc
  lib/drampower/src/MemBankWiseParams.cc
  lib/drampower/src/MemCommand.cc
  lib/drampower/src/MemoryPowerModel.cc
  lib/drampower/src/MemorySpecification.cc
  lib/drampower/src/MemPowerSpec.cc
  lib/drampower/src/MemTimingSpec.cc
  lib/drampower/src/Parameter.cc
  lib/drampower/src/Parametrisable.cc
  lib/drampower/src/TraceParser.cc
  lib/drampower/src/libdrampower/LibDRAMPower.cc
)
set(SRC_SIL_NONE
  sil/none/none.cc
)
set(SRC_SIL_NVME
  sil/nvme/nvme.cc
  sil/nvme/prp.cc
  sil/nvme/queue.cc
)
set(SRC_SIM
  sim/cfg_reader.cc
  sim/engine.cc
  sim/global_config.cc
  sim/main.cc
  sim/standalone_runner.cc
  sim/software_path_factory.cc
  sim/signal.cc
)
set(BRIDGE_SOURCE_DIR
  "${PROJECT_SOURCE_DIR}/../.worktrees/nvmevirt-accelsim-bridge"
)
set(SRC_UTIL
  util/convert.cc
  util/print.cc
  util/stopwatch.cc
)

# Source group for MSVC
SOURCE_GROUP("Source Files\\bil" FILES ${SRC_BIL})
SOURCE_GROUP("Source Files\\igl\\path" FILES ${SRC_IGL_PATH})
SOURCE_GROUP("Source Files\\igl\\request" FILES ${SRC_IGL_REQUEST})
SOURCE_GROUP("Source Files\\igl\\trace" FILES ${SRC_IGL_TRACE})
SOURCE_GROUP("Source Files\\lib\\drampower" FILES ${SRC_LIB_DRAMPOWER})
SOURCE_GROUP("Source Files\\sil\\none" FILES ${SRC_SIL_NONE})
SOURCE_GROUP("Source Files\\sil\\nvme" FILES ${SRC_SIL_NVME})
SOURCE_GROUP("Source Files\\sim" FILES ${SRC_SIM})
SOURCE_GROUP("Source Files\\util" FILES ${SRC_UTIL})

# Define executable
add_executable(simplessd-standalone
  ${SRC_BIL}
  ${SRC_IGL_PATH}
  ${SRC_IGL_REQUEST}
  ${SRC_IGL_TRACE}
  ${SRC_LIB_DRAMPOWER}
  ${SRC_SIL_NONE}
  ${SRC_SIL_NVME}
  ${SRC_SIM}
  ${SRC_UTIL}
)
target_link_libraries(simplessd-standalone simplessd)

add_executable(cosim_main
  ${SRC_BIL}
  ${SRC_IGL_PATH}
  ${SRC_IGL_REQUEST}
  ${SRC_IGL_TRACE}
  ${SRC_LIB_DRAMPOWER}
  ${SRC_SIL_NONE}
  ${SRC_SIL_NVME}
  sim/cfg_reader.cc
  sim/cosim_main.cc
  sim/engine.cc
  sim/global_config.cc
  sim/signal.cc
  sim/software_path_factory.cc
  sim/standalone_runner.cc
  ${SRC_UTIL}
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/accel-sim.cc"
  "${PROJECT_SOURCE_DIR}/../cosim/integration/accel_sim_data_port_real.cc"
)
target_include_directories(cosim_main PRIVATE
  "${PROJECT_SOURCE_DIR}/.."
  "${BRIDGE_SOURCE_DIR}"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/ISA_Def"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/trace-driven"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/trace-parser"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/gpgpu-sim/libcuda"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/gpgpu-sim/src"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/gpgpu-sim/src/gpgpu-sim"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/gpgpu-sim/src/cuda-sim"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/gpgpu-sim/src/intersim2"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/gpgpu-sim/src/intersim2/allocators"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/gpgpu-sim/src/intersim2/arbiters"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/gpgpu-sim/src/intersim2/networks"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/gpgpu-sim/src/intersim2/power"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/gpgpu-sim/src/intersim2/routers"
  "/usr/local/cuda/include"
  "/usr/local/cuda/targets/x86_64-linux/include"
)
target_compile_features(cosim_main PRIVATE cxx_std_17)
target_compile_options(cosim_main PRIVATE -Wno-error)
target_link_libraries(cosim_main
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/gpgpu-sim/libcuda/libcuda.a"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/gpgpu-sim/src/cuda-sim/libptxsim.a"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/gpgpu-sim/src/gpgpu-sim/libgpgpusim.a"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/gpgpu-sim/src/intersim2/libintersim.a"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/gpgpu-sim/src/accelwattch/libaccelwattch.a"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/gpgpu-sim/libentrypoint.a"
  m
  z
  GL
  pthread
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/trace-driven/libtrace-driven.a"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/trace-parser/libtrace-parser.a"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/gpgpu-sim/libcuda/libcuda.a"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/gpgpu-sim/src/cuda-sim/libptxsim.a"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/gpgpu-sim/src/gpgpu-sim/libgpgpusim.a"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/gpgpu-sim/src/intersim2/libintersim.a"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/gpgpu-sim/src/accelwattch/libaccelwattch.a"
  "${PROJECT_SOURCE_DIR}/../accel-sim-framework/gpu-simulator/build/release/gpgpu-sim/libentrypoint.a"
)
target_link_libraries(cosim_main simplessd)
target_link_options(cosim_main PRIVATE -Wl,--allow-multiple-definition)

add_executable(software_path_tests
  tests/software_path/test_main.cc
  tests/software_path/test_cpu_staged_model.cc
  tests/software_path/test_aio_path.cc
  tests/software_path/test_cpu_staged_runtime_path.cc
  tests/software_path/test_direct_gds_runtime_path.cc
  tests/software_path/test_nvfs_path.cc
  tests/software_path/test_software_path_factory.cc
  tests/software_path/test_simulated_kernel_aio_path.cc
  tests/software_path/test_simulated_libaio.cc
  tests/software_path/test_simulated_nvfs.cc
  tests/software_path/test_simulated_cufile.cc
  igl/path/aio_path.cc
  igl/path/cpu_staged_model.cc
  igl/path/cpu_staged_runtime_path.cc
  igl/path/direct_gds_runtime_path.cc
  igl/path/simulated_cufile.cc
  igl/path/simulated_libaio.cc
  igl/path/simulated_kernel_aio_path.cc
  igl/path/simulated_nvfs.cc
  igl/path/nvfs_path.cc
  sim/engine.cc
  sim/global_config.cc
  sim/software_path_factory.cc
  util/convert.cc
  util/stopwatch.cc
)
target_include_directories(software_path_tests PRIVATE ${PROJECT_SOURCE_DIR})
add_test(NAME software_path_tests COMMAND software_path_tests)
