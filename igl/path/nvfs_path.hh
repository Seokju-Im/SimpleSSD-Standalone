#pragma once

#include "igl/path/block_io_target.hh"
#include "igl/path/software_path_interface.hh"

namespace IGL {

class NVFSPath : public SoftwarePathInterface {
 private:
  BlockIOTarget &target;

 public:
  explicit NVFSPath(BlockIOTarget &);

  void submitIO(BIL::BIO &) override;
  void printStats(std::ostream &) override;
};

}  // namespace IGL
