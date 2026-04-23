void runCPUSTagedModelTests();
void runAIOPathTests();
void runSimulatedKernelAioPathTests();
void runCPUStagedRuntimePathTests();
void runDirectGdsRuntimePathTests();
void runSimulatedLibaioTests();
void runSimulatedNvfsTests();
void runSimulatedCuFileTests();
void runNVFSPathTests();
void runSoftwarePathFactoryTests();

int main() {
  runCPUSTagedModelTests();
  runAIOPathTests();
  runSimulatedKernelAioPathTests();
  runCPUStagedRuntimePathTests();
  runDirectGdsRuntimePathTests();
  runSimulatedLibaioTests();
  runSimulatedNvfsTests();
  runSimulatedCuFileTests();
  runNVFSPathTests();
  runSoftwarePathFactoryTests();
  return 0;
}
