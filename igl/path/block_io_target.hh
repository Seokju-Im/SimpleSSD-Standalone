#pragma once

#include <ostream>

#include "bil/entry.hh"

namespace IGL {

class BlockIOTarget {
 public:
  virtual ~BlockIOTarget() {}
  virtual void submitIO(BIL::BIO &) = 0;
  virtual void printStats(std::ostream &) = 0;
};

class BlockIOEntryTarget : public BlockIOTarget {
 private:
  BIL::BlockIOEntry &entry;

 public:
  explicit BlockIOEntryTarget(BIL::BlockIOEntry &e) : entry(e) {}
  void submitIO(BIL::BIO &bio) override;
  void printStats(std::ostream &out) override;
};

}  // namespace IGL
