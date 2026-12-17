// AtomicsVoxelEngine native — tiny persistent thread pool with parallel_for (uses every hardware thread).
#pragma once
#include <thread>
#include <vector>
#include <atomic>
#include <functional>
#include <mutex>
#include <condition_variable>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

struct Jobs {
  std::vector<std::thread> threads;
  std::mutex m; std::condition_variable cv, done;
  std::function<void(int, int)> fn;     // (index, threadId)
  std::atomic<int> next{ 0 }; int count = 0, active = 0; uint64_t gen = 0; bool quit = false;
  int nthreads;

  Jobs() : Jobs((int)std::max(1u, std::thread::hardware_concurrency()), false) {}
  // n threads in total (the caller of parallel_for is thread 0); lowPriority marks the workers below normal
  // so a background pool never steals time from the frame thread's own pool
  Jobs(int n, bool lowPriority) {
    nthreads = std::max(1, n);
    for (int t = 1; t < nthreads; t++) {
      threads.emplace_back([this, t] { worker(t); });
#ifdef _WIN32
      if (lowPriority) SetThreadPriority((HANDLE)threads.back().native_handle(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    }
  }
  ~Jobs() { { std::lock_guard<std::mutex> l(m); quit = true; } cv.notify_all(); for (auto& t : threads) t.join(); }
  void worker(int tid) {
    uint64_t seen = 0;
    for (;;) {
      { std::unique_lock<std::mutex> l(m); cv.wait(l, [&] { return quit || gen != seen; }); if (quit) return; seen = gen; }
      run(tid);
      { std::lock_guard<std::mutex> l(m); if (--active == 0) done.notify_one(); }
    }
  }
  void run(int tid) { int i; while ((i = next.fetch_add(1)) < count) fn(i, tid); }
  // fn(i, tid) for i in [0, n); tid in [0, nthreads)
  void parallel_for(int n, const std::function<void(int, int)>& f) {
    if (n <= 0) return;
    if (n == 1 || nthreads == 1) { for (int i = 0; i < n; i++) f(i, 0); return; }
    { std::lock_guard<std::mutex> l(m); fn = f; count = n; next = 0; active = nthreads - 1; gen++; }
    cv.notify_all();
    run(0);
    std::unique_lock<std::mutex> l(m); done.wait(l, [&] { return active == 0; });
  }
};
inline Jobs& jobs() { static Jobs j; return j; }

// One background task at a time on its own dispatcher thread, fanned out over a low-priority pool.
// The frame thread launches a batch, keeps rendering, and collects the results on a later frame.
struct BgTask {
  Jobs pool;
  std::thread th; std::mutex m; std::condition_variable cv;
  std::function<void()> work; bool busy = false, quit = false;
  BgTask() : pool(std::max(2, (int)std::thread::hardware_concurrency() / 2), true) {
    th = std::thread([this] {
      for (;;) {
        std::function<void()> w;
        { std::unique_lock<std::mutex> l(m); cv.wait(l, [&] { return quit || (busy && work); }); if (quit) return; w = std::move(work); work = nullptr; }
        w();
        { std::lock_guard<std::mutex> l(m); busy = false; }
        cv.notify_all();
      }
    });
#ifdef _WIN32
    SetThreadPriority((HANDLE)th.native_handle(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
  }
  ~BgTask() { wait(); { std::lock_guard<std::mutex> l(m); quit = true; } cv.notify_all(); th.join(); }
  void launch(std::function<void()> f) { { std::lock_guard<std::mutex> l(m); busy = true; work = std::move(f); } cv.notify_all(); }
  bool done() { std::lock_guard<std::mutex> l(m); return !busy; }
  void wait() { std::unique_lock<std::mutex> l(m); cv.wait(l, [&] { return !busy; }); }
};
inline BgTask& bgTask() { static BgTask t; return t; }
