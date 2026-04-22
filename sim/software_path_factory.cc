#include "sim/software_path_factory.hh"

#include <stdexcept>

#include "igl/path/aio_path.hh"
#include "igl/path/block_io_target.hh"
#include "igl/path/nvfs_path.hh"
#include "sim/engine.hh"

std::unique_ptr<IGL::SoftwarePathInterface> makeSoftwarePath(
    Config &config, Engine &engine, IGL::BlockIOTarget &target) {
  return makeSoftwarePath(config.readUint(GLOBAL_SOFTWARE_PATH), engine, target,
                          IGL::PathVisibilitySink{});
}

std::unique_ptr<IGL::SoftwarePathInterface> makeSoftwarePath(
    Config &config,
    Engine &engine,
    IGL::BlockIOTarget &target,
    IGL::PathVisibilitySink visibilitySink) {
  return makeSoftwarePath(config.readUint(GLOBAL_SOFTWARE_PATH), engine, target,
                          std::move(visibilitySink));
}

std::unique_ptr<IGL::SoftwarePathInterface> makeSoftwarePath(
    uint64_t softwarePath, Engine &engine, IGL::BlockIOTarget &target) {
  return makeSoftwarePath(softwarePath, engine, target,
                          IGL::PathVisibilitySink{});
}

std::unique_ptr<IGL::SoftwarePathInterface> makeSoftwarePath(
    uint64_t softwarePath,
    Engine &engine,
    IGL::BlockIOTarget &target,
    IGL::PathVisibilitySink visibilitySink) {
  switch (softwarePath) {
    case SOFTWARE_PATH_AIO: {
      IGL::CPUStagedParams cpuParams;
      return std::unique_ptr<IGL::SoftwarePathInterface>(
          new IGL::AIOPath(engine, target, cpuParams,
                           IGL::AIOPath::LowerSubmitObserver{},
                           std::move(visibilitySink)));
    }
    case SOFTWARE_PATH_NVFS:
      return std::unique_ptr<IGL::SoftwarePathInterface>(
          new IGL::NVFSPath(engine, target, std::move(visibilitySink)));
    default:
      throw std::invalid_argument("invalid software path");
  }
}
