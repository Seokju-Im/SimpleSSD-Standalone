#include "sim/standalone_runner.hh"

#include <chrono>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <mutex>
#include <new>
#include <thread>
#include <vector>

#include "bil/entry.hh"
#include "igl/path/block_io_target.hh"
#include "igl/request/request_generator.hh"
#include "igl/trace/trace_replayer.hh"
#include "sil/none/none.hh"
#include "sil/nvme/nvme.hh"
#include "sim/cfg_reader.hh"
#include "sim/engine.hh"
#include "sim/global_config.hh"
#include "sim/signal.hh"
#include "sim/software_path_factory.hh"
#include "simplessd/util/simplessd.hh"
#include "util/print.hh"

// Global objects
Engine engine;
ConfigReader simConfig;
BIL::DriverInterface *pInterface = nullptr;
BIL::BlockIOEntry *pBIOEntry = nullptr;
IGL::BlockIOTarget *pBlockTarget = nullptr;
IGL::SoftwarePathInterface *pSoftwarePath = nullptr;
IGL::IOGenerator *pIOGen = nullptr;
std::ostream *pLog = nullptr;
std::ostream *pDebugLog = nullptr;
std::ostream *pLatencyFile = nullptr;
std::thread *pThread = nullptr;
std::mutex killLock;
SimpleSSD::Event statEvent;
std::vector<SimpleSSD::Stats> statList;
std::ofstream logOut;
std::ofstream debugLogOut;
std::ofstream latencyFile;
bool cleanupCompleted = false;
bool skipFinalCpuPowerStats = false;

bool ShouldSkipFinalCpuPowerStats() {
  const char *value = std::getenv("SIMPLESSD_COSIM_SKIP_FINAL_CPU_POWER_STATS");
  return value != nullptr && value[0] != '\0' && value[0] != '0';
}

// Declaration
int cleanupAndReturn(int);
void cleanupSignal(int);
void statistics(uint64_t);
void threadFunc(int);
void cleanupResources(uint64_t);
void resetRunState();

void joinPath(std::string &lhs, std::string &rhs) {
  if (rhs.front() == '/') {
    // Assume absolute path
    lhs = rhs;
  }
  else if (lhs.back() == '/') {
    lhs += rhs;
  }
  else {
    lhs += '/';
    lhs += rhs;
  }
}

int RunStandaloneWithOptions(const StandaloneRunOptions &options) {
  cleanupCompleted = false;
  skipFinalCpuPowerStats = ShouldSkipFinalCpuPowerStats();

  // Check argument
  if (options.sim_config_path.empty() || options.simplessd_config_path.empty() ||
      options.output_dir.empty()) {
    std::cerr << " Invalid standalone options!" << std::endl;
    return 1;
  }

  // Install signal handler
  installSignalHandler(cleanupSignal);

  // Read simulation config file
  if (!simConfig.init(options.sim_config_path.c_str())) {
    std::cerr << " Failed to open simulation configuration file!" << std::endl;

    return 2;
  }

  // Log setting
  bool noLogPrintOnScreen = true;

  std::string logPath = simConfig.readString(CONFIG_GLOBAL, GLOBAL_LOG_FILE);
  std::string debugLogPath =
      simConfig.readString(CONFIG_GLOBAL, GLOBAL_DEBUG_LOG_FILE);
  std::string latencyLogPath =
      simConfig.readString(CONFIG_GLOBAL, GLOBAL_LATENCY_LOG_FILE);

  if (logPath.compare("STDOUT") == 0) {
    noLogPrintOnScreen = false;
    pLog = &std::cout;
  }
  else if (logPath.compare("STDERR") == 0) {
    noLogPrintOnScreen = false;
    pLog = &std::cerr;
  }
  else if (logPath.length() != 0) {
    std::string full(options.output_dir);

    joinPath(full, logPath);
    logOut.open(full);

    if (!logOut.is_open()) {
      std::cerr << " Failed to open log file: " << full << std::endl;

      return cleanupAndReturn(3);
    }

    pLog = &logOut;
  }

  if (debugLogPath.compare("STDOUT") == 0) {
    noLogPrintOnScreen = false;
    pDebugLog = &std::cout;
  }
  else if (debugLogPath.compare("STDERR") == 0) {
    noLogPrintOnScreen = false;
    pDebugLog = &std::cerr;
  }
  else if (debugLogPath.length() != 0) {
    std::string full(options.output_dir);

    joinPath(full, debugLogPath);
    debugLogOut.open(full);

    if (!debugLogOut.is_open()) {
      std::cerr << " Failed to open log file: " << full << std::endl;

      return cleanupAndReturn(3);
    }

    pDebugLog = &debugLogOut;
  }

  if (latencyLogPath.length() != 0) {
    std::string full(options.output_dir);

    joinPath(full, latencyLogPath);
    latencyFile.open(full);

    if (!latencyFile.is_open()) {
      std::cerr << " Failed to open log file: " << full << std::endl;

      return cleanupAndReturn(3);
    }

    pLatencyFile = &latencyFile;
  }

  // Initialize SimpleSSD
  auto ssdConfig =
      initSimpleSSDEngine(&engine, pDebugLog, pDebugLog,
                          options.simplessd_config_path.c_str());

  // Create Driver
  switch (simConfig.readUint(CONFIG_GLOBAL, GLOBAL_INTERFACE)) {
    case INTERFACE_NONE:
      pInterface = new SIL::None::Driver(engine, ssdConfig);

      break;
    case INTERFACE_NVME:
      pInterface = new SIL::NVMe::Driver(engine, ssdConfig);

      break;
    default:
      std::cerr << " Undefined interface specified." << std::endl;

      return cleanupAndReturn(4);
  }

  // Create Block I/O Layer
  pBIOEntry =
      new BIL::BlockIOEntry(simConfig, engine, pInterface, pLatencyFile);
  pBlockTarget = new IGL::BlockIOEntryTarget(*pBIOEntry);

  pSoftwarePath =
      makeSoftwarePath(simConfig.readUint(CONFIG_GLOBAL, GLOBAL_SOFTWARE_PATH),
                       engine, *pBlockTarget, options.visibility_sink)
          .release();

  std::function<void()> endCallback = []() {
    // If stat printout is scheduled, delete it
    if (simConfig.readUint(CONFIG_GLOBAL, GLOBAL_LOG_PERIOD) > 0) {
      engine.descheduleEvent(statEvent);
    }

    // Stop simulation
    engine.stopEngine();
  };

  // Create I/O generator
  switch (simConfig.readUint(CONFIG_GLOBAL, GLOBAL_SIM_MODE)) {
    case MODE_REQUEST_GENERATOR:
      pIOGen = new IGL::RequestGenerator(
          engine, *pSoftwarePath, endCallback, simConfig);

      break;
    case MODE_TRACE_REPLAYER:
      pIOGen = new IGL::TraceReplayer(
          engine, *pSoftwarePath, endCallback, simConfig);

      break;
    default:
      std::cerr << " Undefined simulation mode specified." << std::endl;

      return cleanupAndReturn(5);
  }

  std::function<void()> beginCallback = []() {
    uint64_t bytesize;
    uint32_t bs;

    pInterface->getInfo(bytesize, bs);
    pIOGen->init(bytesize, bs);
    pIOGen->begin();
  };

  // Insert stat event
  pInterface->initStats(statList);

  if (simConfig.readUint(CONFIG_GLOBAL, GLOBAL_LOG_PERIOD) > 0) {
    statEvent = engine.allocateEvent([](uint64_t tick) {
      statistics(tick);

      engine.scheduleEvent(
          statEvent,
          tick + simConfig.readUint(CONFIG_GLOBAL, GLOBAL_LOG_PERIOD) *
                     1000000000ULL);
    });
    engine.scheduleEvent(
        statEvent,
        simConfig.readUint(CONFIG_GLOBAL, GLOBAL_LOG_PERIOD) * 1000000000ULL);
  }

  // Do Simulation
  std::cout << "********** Begin of simulation **********" << std::endl;

  pInterface->init(beginCallback);

  if (noLogPrintOnScreen) {
    int period = (int)simConfig.readUint(CONFIG_GLOBAL, GLOBAL_PROGRESS_PERIOD);

    if (period > 0) {
      pThread = new std::thread(threadFunc, period);
    }
  }

  while (engine.doNextEvent())
    ;

  return cleanupAndReturn(0);
}

int cleanupAndReturn(int rc) {
  cleanupResources(engine.getCurrentTick());
  resetRunState();
  return rc;
}

void cleanupSignal(int) {
  if (engine.getCurrentTick() == 0) {
    // Exit program
    exit(0);
  }

  cleanupResources(engine.getCurrentTick());

  // Exit program
  exit(0);
}

void cleanupResources(uint64_t tick) {
  if (cleanupCompleted) {
    return;
  }

  cleanupCompleted = true;

  std::unique_lock<std::mutex> lock(killLock);

  if (tick > 0) {
    // Print last statistics
    statistics(tick);

    // Erase progress
    printf("\33[2K                                                           \r");

    if (pIOGen != nullptr) {
      pIOGen->printStats(std::cout);
    }
    engine.printStats(std::cout);

    std::cout << "End of simulation @ tick " << tick << std::endl;
  }

  // Cleanup all here
  delete pIOGen;
  pIOGen = nullptr;
  delete pSoftwarePath;
  pSoftwarePath = nullptr;
  delete pBlockTarget;
  pBlockTarget = nullptr;
  if (skipFinalCpuPowerStats) {
    SimpleSSD::deInitCPU();
  }
  else {
    releaseSimpleSSDEngine();
  }
  delete pInterface;
  pInterface = nullptr;

  if (pThread) {
    pThread->join();

    delete pThread;
    pThread = nullptr;
  }

  delete pBIOEntry;  // Used by progress thread
  pBIOEntry = nullptr;

  if (logOut.is_open()) {
    logOut.close();
  }
  if (debugLogOut.is_open()) {
    debugLogOut.close();
  }
  if (latencyFile.is_open()) {
    latencyFile.close();
  }
}

void resetRunState() {
  simConfig = ConfigReader();
  statList.clear();
  statEvent = 0;
  pInterface = nullptr;
  pBIOEntry = nullptr;
  pBlockTarget = nullptr;
  pSoftwarePath = nullptr;
  pIOGen = nullptr;
  pLog = nullptr;
  pDebugLog = nullptr;
  pLatencyFile = nullptr;
  pThread = nullptr;
  cleanupCompleted = false;
  skipFinalCpuPowerStats = false;

  logOut.clear();
  debugLogOut.clear();
  latencyFile.clear();

  engine.~Engine();
  new (&engine) Engine();
}

void statistics(uint64_t tick) {
  if (pLog == nullptr) {
    return;
  }

  std::ostream &out = *pLog;
  std::vector<double> stat;
  uint64_t count = 0;

  pInterface->getStats(stat);

  count = statList.size();

  if (count != stat.size()) {
    std::cerr << " Stat list length mismatch" << std::endl;

    std::terminate();
  }

  out << "Periodic log printout @ tick " << tick << std::endl;

  for (uint64_t i = 0; i < count; i++) {
    print(out, statList[i].name, 40);
    out << "\t";
    print(out, stat[i], 20);
    out << "\t" << statList[i].desc << std::endl;
  }

  out << "End of log @ tick " << tick << std::endl;
}

void threadFunc(int tick) {
  uint64_t current;
  uint64_t old = 0;
  float progress;
  auto duration = std::chrono::seconds(tick);
  BIL::Progress data;

  while (true) {
    std::this_thread::sleep_for(duration);

    if (killLock.try_lock()) {
      killLock.unlock();
    }
    else {
      break;
    }

    engine.getStat(current);
    pIOGen->getProgress(progress);
    pBIOEntry->getProgress(data);

    printf("\33[2K*** Progress: %.2f%% (%lf ops) IOPS: %" PRIu64 " BW: %" PRIu64
           " B/s Avg. Lat: %" PRIu64 " ps\r",
           progress * 100.f, (double)(current - old) / tick, data.iops,
           data.bandwidth, data.latency);
    fflush(stdout);

    old = current;
  }
}
