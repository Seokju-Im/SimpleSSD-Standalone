#include "igl/path/simulated_kernel_aio_path.hh"

#include <cstdlib>
#include <cassert>

namespace IGL {

void SimulatedKernelAioPath::submit(Context &ctx, uint64_t requestId,
                                    uint64_t submitTick) {
  Completion completion{requestId, submitTick, 0};
  std::pair<std::unordered_map<uint64_t, Completion>::iterator, bool> inserted =
      ctx.outstanding.emplace(requestId, completion);
  if (!inserted.second) {
    std::abort();
  }
  assert(inserted.second);
}

void SimulatedKernelAioPath::complete(Context &ctx, uint64_t requestId,
                                      uint64_t completeTick) {
  std::unordered_map<uint64_t, Completion>::iterator iter =
      ctx.outstanding.find(requestId);
  if (iter == ctx.outstanding.end()) {
    std::abort();
  }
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

void SimulatedKernelAioPath::requeueFront(Context &ctx,
                                          const Completion &completion) {
  ctx.completed.push_front(completion);
}

}  // namespace IGL
