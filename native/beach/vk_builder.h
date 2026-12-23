// Pipelines made in the background. The driver works minutes on the long shaders after an update, and nobody should have to wait
// for the last of them: the game starts as soon as it has what it cannot do without, and draws with simpler shaders until the
// others are ready.
#pragma once
#include "vk_flight.h"
#include <atomic>
#include <functional>
#include <mutex>
#include <string>

namespace vk {

struct Builder {
  // the game waits for NEEDED; LATER is what it can go without for a while
  enum When { NEEDED, LATER };

  int ready(When w) const { return done[w]; }

  int all(When w) const { return (int)jobs[w].size(); }

  bool finished() const { return ready(NEEDED) == all(NEEDED) && ready(LATER) == all(LATER); }

  // Each kind is made in the order it was added in. to: where the pipeline goes once it is ready, see take()
  void add(When when, const char* name, VkPipeline& to, std::function<VkPipeline()> make) {
    jobs[when].push_back({ name, &to, std::move(make) });
  }

  // as many at a time as half the processors, and as the free memory holds: eight long shaders at once took 16 GB
  void start(Flight& made_) {
    made = &made_;
    began = kept = GetTickCount64();
    MEMORYSTATUSEX m{ sizeof m };
    GlobalMemoryStatusEx(&m);
    const int fit = int(m.ullAvailPhys / 1'900'000'000),
              n = std::clamp(std::min((int)std::thread::hardware_concurrency() / 2, fit), 1, 8);
    for (int i = 0; i < n; i++) std::thread([this] { work(); }).detach();
  }

  // The thread that records the frames hands the finished pipelines to the rest of the program, between two frames. The simpler
  // ones they take over from are kept: a frame that uses them may still be on the card
  bool take() {
    std::vector<Done> now;
    {
      std::lock_guard lock(m);
      if (!error.empty()) throw std::runtime_error(error);
      now.swap(fresh);
    }
    for (const Done& d : now) {
      *d.to = d.p;
      if (made) made->called[d.p] = d.name;
    }
    return !now.empty();
  }

  // for the tests: what took how long
  std::string report() {
    std::lock_guard lock(m);
    return times;
  }

private:
  struct Job {
    const char* name;
    VkPipeline* to;
    std::function<VkPipeline()> make;
  };

  struct Done {
    VkPipeline* to;
    VkPipeline p;
    const char* name;
  };

  std::vector<Job> jobs[2];  // not changed any more once the threads run
  std::atomic<int> next[2] = {}, done[2] = {};
  std::mutex m;  // for all that follows
  std::vector<Done> fresh;
  std::string error, times;
  Flight* made = nullptr;
  ULONGLONG began = 0, kept = 0;

  void work() {
    for (int w : { NEEDED, LATER }) {
      // the game is running by now, and it comes first
      if (w == LATER) SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
      for (int i; (i = next[w]++) < (int)jobs[w].size();) one(jobs[w][i], w);
    }
  }

  void one(const Job& j, int w) {
    const ULONGLONG from = GetTickCount64();
    VkPipeline p = VK_NULL_HANDLE;
    std::string wrong;
    Pipelines::making = j.name;
    try {
      p = j.make();
    } catch (const std::exception& e) { wrong = std::string(j.name) + ": " + e.what(); }
    const ULONGLONG till = GetTickCount64();
    bool save = false;
    {
      std::lock_guard lock(m);
      if (p) fresh.push_back({ j.to, p, j.name });
      else if (w == NEEDED) error = wrong;  // without one of the others the simpler shader stays
      char b[200];
      snprintf(b, sizeof b, "  %-14s %-6s %7.1f s, ready after %7.1f s %s\n", j.name, w == NEEDED ? "needed" : "later",
               (till - from) * 1e-3, (till - began) * 1e-3, wrong.c_str());
      times += b;
      // to the file every half minute, so a start that is broken off has not been for nothing
      if (till - kept > 30000) {
        kept = till;
        save = true;
      }
    }
    done[w]++;
    if (save || finished()) made->saveMade();
  }
};

}  // namespace vk
