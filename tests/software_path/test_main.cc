void runCPUSTagedModelTests();
void runAIOPathTests();
void runSimulatedKernelAioPathTests();
void runCPUStagedRuntimePathTests();
void runSimulatedLibaioTests();

int main() {
  runCPUSTagedModelTests();
  runAIOPathTests();
  runSimulatedKernelAioPathTests();
  runCPUStagedRuntimePathTests();
  runSimulatedLibaioTests();
  return 0;
}
