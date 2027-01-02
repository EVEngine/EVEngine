// eve-test-policy:
// {"schema":"evengine.test-policy","version":1,"role":"helper","module":"video","default":"module-composition"}

#include "zeroerr/unittest.h"

int main(int argc, char** argv) { return zeroerr::UnitTest().parseArgs(argc, const_cast<const char**>(argv)).run(); }
