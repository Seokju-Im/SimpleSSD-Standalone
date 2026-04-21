void runCPUSTagedModelTests();
void runAIOPathTests();
void runSimulatedKernelAioPathTests();
void runCPUStagedRuntimePathTests();
void runDirectGdsRuntimePathTests();
void runSimulatedLibaioTests();
void runSimulatedNvfsTests();
void runSimulatedCuFileTests();

int main() {
  runCPUSTagedModelTests();
  runAIOPathTests();
  runSimulatedKernelAioPathTests();
  runCPUStagedRuntimePathTests();
  runDirectGdsRuntimePathTests();
  runSimulatedLibaioTests();
  runSimulatedNvfsTests();
  runSimulatedCuFileTests();
  return 0;
}
