#pragma once

#include "bil/entry.hh"

namespace IGL {

class SoftwarePathInterface {
 public:
  virtual ~SoftwarePathInterface() {}
  virtual void submitIO(BIL::BIO &) = 0;
};

}  // namespace IGL
