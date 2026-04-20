#pragma once

#include <ostream>

#include "bil/entry.hh"

namespace IGL {

class SoftwarePathInterface {
 public:
  virtual ~SoftwarePathInterface() {}
  virtual void submitIO(BIL::BIO &) = 0;
  virtual void printStats(std::ostream &) = 0;
};

}  // namespace IGL
