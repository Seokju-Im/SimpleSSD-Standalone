#include "igl/path/block_io_target.hh"

namespace IGL {

void BlockIOEntryTarget::submitIO(BIL::BIO &bio) {
  entry.submitIO(bio);
}

}  // namespace IGL
