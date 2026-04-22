#include <cassert>
#include <signal.h>
#include <stdexcept>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include "igl/path/simulated_kernel_aio_path.hh"

namespace {

void assertDuplicateSubmitFails() {
  pid_t pid = fork();
  assert(pid >= 0);

  if (pid == 0) {
    IGL::SimulatedKernelAioPath::Context ctx(4);
    IGL::SimulatedKernelAioPath path;
    path.submit(ctx, 55, 100);
    path.submit(ctx, 55, 200);
    _exit(0);
  }

  int status = 0;
  pid_t waited = waitpid(pid, &status, 0);
  assert(waited == pid);
  assert(WIFSIGNALED(status));
  assert(WTERMSIG(status) == SIGABRT);
}

void assertCapacitySubmitAborts() {
  pid_t pid = fork();
  assert(pid >= 0);

  if (pid == 0) {
    IGL::SimulatedKernelAioPath::Context ctx(1);
    IGL::SimulatedKernelAioPath path;
    path.submitBatch(ctx, {{61, 100}});
    path.complete(ctx, 61, 200);
    path.submit(ctx, 62, 300);
    _exit(0);
  }

  int status = 0;
  pid_t waited = waitpid(pid, &status, 0);
  assert(waited == pid);
  assert(WIFSIGNALED(status));
  assert(WTERMSIG(status) == SIGABRT);
}

template <typename Fn>
void expectRuntimeError(Fn &&fn) {
  bool threw = false;
  try {
    fn();
  } catch (const std::runtime_error &) {
    threw = true;
  }
  assert(threw);
}

}  // namespace

void runSimulatedKernelAioPathTests() {
  using namespace IGL;

  SimulatedKernelAioPath::Context ctx(8);
  SimulatedKernelAioPath path;

  assert(ctx.maxEvents() == 8);
  assert(ctx.outstandingCount() == 0);
  assert(ctx.completedCount() == 0);

  path.submit(ctx, 11, 100);
  path.submit(ctx, 12, 110);

  assert(ctx.outstandingCount() == 2);
  assert(ctx.completedCount() == 0);

  path.complete(ctx, 11, 200);
  path.complete(ctx, 12, 220);

  assert(ctx.outstandingCount() == 0);
  assert(ctx.completedCount() == 2);

  auto wouldBlock = path.getEventsWithTimeout(ctx, 3, 4, false);
  assert(wouldBlock.events.empty());
  assert(wouldBlock.wouldBlock);
  assert(!wouldBlock.timedOut);
  assert(ctx.completedCount() == 2);

  auto timedOut = path.getEventsWithTimeout(ctx, 3, 4, true);
  assert(timedOut.events.size() == 2);
  assert(!timedOut.wouldBlock);
  assert(timedOut.timedOut);
  assert(timedOut.events[0].requestId == 11);
  assert(timedOut.events[1].requestId == 12);
  assert(ctx.completedCount() == 0);

  path.submit(ctx, 21, 300);
  path.submit(ctx, 22, 310);
  path.complete(ctx, 21, 400);
  path.complete(ctx, 22, 420);

  std::vector<SimulatedKernelAioPath::Completion> one = path.getEvents(ctx, 1, 1);
  assert(one.size() == 1);
  assert(one[0].requestId == 21);
  assert(one[0].submitTick == 300);
  assert(one[0].completeTick == 400);
  assert(ctx.completedCount() == 1);

  std::vector<SimulatedKernelAioPath::Completion> rest = path.getEvents(ctx, 1, 2);
  assert(rest.size() == 1);
  assert(rest[0].requestId == 22);
  assert(rest[0].submitTick == 310);
  assert(rest[0].completeTick == 420);
  assert(ctx.completedCount() == 0);

  std::vector<uint64_t> lowered;
  size_t lowerSubmitted = path.submitBatch(
      ctx, {{31, 500}, {32, 510}},
      [&](const SimulatedKernelAioPath::LowerSubmission &sub) {
        lowered.push_back(sub.requestId);
        assert(sub.submitTick == (sub.requestId == 31 ? 500 : 510));
      });
  assert(lowerSubmitted == 2);
  assert(lowered.size() == 2);
  assert(lowered[0] == 31);
  assert(lowered[1] == 32);
  assert(ctx.outstandingCount() == 2);

  path.complete(ctx, 31, 600);
  path.complete(ctx, 32, 610);
  auto loweredEvents = path.getEvents(ctx, 1, 2);
  assert(loweredEvents.size() == 2);
  assert(loweredEvents[0].requestId == 31);
  assert(loweredEvents[0].submitTick == 500);
  assert(loweredEvents[0].completeTick == 600);
  assert(loweredEvents[1].requestId == 32);
  assert(loweredEvents[1].submitTick == 510);
  assert(loweredEvents[1].completeTick == 610);
  assert(ctx.completedCount() == 0);

  SimulatedKernelAioPath::Context rollbackCtx(8);
  std::vector<uint64_t> rollbackLowered;
  expectRuntimeError([&] {
    (void)path.submitBatch(
        rollbackCtx, {{41, 700}, {42, 710}},
        [&](const SimulatedKernelAioPath::LowerSubmission &sub) {
          rollbackLowered.push_back(sub.requestId);
          if (sub.requestId == 42) {
            throw std::runtime_error("lower submit failed");
          }
        });
  });
  assert(rollbackLowered.size() == 2);
  assert(rollbackCtx.outstandingCount() == 0);
  assert(rollbackCtx.completedCount() == 0);

  size_t legacySubmitted = path.submitBatch(ctx, {{51, 800}});
  assert(legacySubmitted == 1);
  assert(ctx.outstandingCount() == 1);
  path.complete(ctx, 51, 900);
  auto legacyDone = path.getEvents(ctx, 1, 1);
  assert(legacyDone.size() == 1);
  assert(legacyDone[0].requestId == 51);
  assert(legacyDone[0].submitTick == 800);
  assert(legacyDone[0].completeTick == 900);

  SimulatedKernelAioPath::Context batchCapacityCtx(1);
  SimulatedKernelAioPath batchCapacityPath;
  size_t batchCapacitySubmitted =
      batchCapacityPath.submitBatch(batchCapacityCtx, {{71, 100}});
  assert(batchCapacitySubmitted == 1);
  batchCapacityPath.complete(batchCapacityCtx, 71, 200);
  expectRuntimeError([&] {
    (void)batchCapacityPath.submitBatch(batchCapacityCtx, {{72, 300}});
  });

  assertDuplicateSubmitFails();
  assertCapacitySubmitAborts();
}
