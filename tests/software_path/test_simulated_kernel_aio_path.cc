#include <cassert>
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

  assertDuplicateSubmitFails();
}
