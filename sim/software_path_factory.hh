#pragma once

#ifndef __SIM_SOFTWARE_PATH_FACTORY__
#define __SIM_SOFTWARE_PATH_FACTORY__

#include <memory>

#include "igl/path/path_visibility_result.hh"
#include "igl/path/software_path_interface.hh"
#include "sim/global_config.hh"

class Engine;

namespace IGL {
class BlockIOTarget;
}

std::unique_ptr<IGL::SoftwarePathInterface> makeSoftwarePath(
    Config &, Engine &, IGL::BlockIOTarget &);
std::unique_ptr<IGL::SoftwarePathInterface> makeSoftwarePath(
    Config &, Engine &, IGL::BlockIOTarget &, IGL::PathVisibilitySink);

std::unique_ptr<IGL::SoftwarePathInterface> makeSoftwarePath(
    uint64_t, Engine &, IGL::BlockIOTarget &);
std::unique_ptr<IGL::SoftwarePathInterface> makeSoftwarePath(
    uint64_t, Engine &, IGL::BlockIOTarget &, IGL::PathVisibilitySink);

#endif
