#include "igl/path/nvfs_path.hh"

namespace IGL {

NVFSPath::NVFSPath(BlockIOTarget &t) : target(t) {}

void NVFSPath::submitIO(BIL::BIO &bio) {
  target.submitIO(bio);
}

void NVFSPath::printStats(std::ostream &out) {
  target.printStats(out);
}

}  // namespace IGL
