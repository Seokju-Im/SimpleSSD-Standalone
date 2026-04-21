void runCPUSTagedModelTests();
void runAIOPathTests();
void runSimulatedKernelAioPathTests();
void runCPUStagedRuntimePathTests();
void runDirectGdsRuntimePathTests();
void runSimulatedLibaioTests();
void runSimulatedNvfsTests();

int main() {
  runCPUSTagedModelTests();
  runAIOPathTests();
  runSimulatedKernelAioPathTests();
  runCPUStagedRuntimePathTests();
  runDirectGdsRuntimePathTests();
  runSimulatedLibaioTests();
  runSimulatedNvfsTests();
  return 0;
}
