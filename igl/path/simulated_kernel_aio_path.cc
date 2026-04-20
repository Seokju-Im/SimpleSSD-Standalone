#include "igl/path/simulated_kernel_aio_path.hh"

#include <cassert>

namespace IGL {

void SimulatedKernelAioPath::submit(Context &ctx, uint64_t requestId,
                                    uint64_t submitTick) {
  Completion completion{requestId, submitTick, 0};
  ctx.outstanding.emplace(requestId, completion);
}

void SimulatedKernelAioPath::complete(Context &ctx, uint64_t requestId,
                                      uint64_t completeTick) {
  std::unordered_map<uint64_t, Completion>::iterator iter =
      ctx.outstanding.find(requestId);
  assert(iter != ctx.outstanding.end());

  iter->second.completeTick = completeTick;
  ctx.completed.push_back(iter->second);
  ctx.outstanding.erase(iter);
}

std::vector<SimulatedKernelAioPath::Completion>
SimulatedKernelAioPath::getEvents(Context &ctx, size_t minNr, size_t nr) {
  std::vector<Completion> completions;

  if (ctx.completed.size() < minNr) {
    return completions;
  }

  while (!ctx.completed.empty() && completions.size() < nr) {
    completions.push_back(ctx.completed.front());
    ctx.completed.pop_front();
  }

  return completions;
}

}  // namespace IGL
