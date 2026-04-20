void runCPUSTagedModelTests();
void runAIOPathTests();
void runSimulatedKernelAioPathTests();
void runCPUStagedRuntimePathTests();
void runDirectGdsRuntimePathTests();
void runSimulatedLibaioTests();

int main() {
  runCPUSTagedModelTests();
  runAIOPathTests();
  runSimulatedKernelAioPathTests();
  runCPUStagedRuntimePathTests();
  runDirectGdsRuntimePathTests();
  runSimulatedLibaioTests();
  return 0;
}
