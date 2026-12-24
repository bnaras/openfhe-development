// Gate A lock test: does the first lock of a statically initialized rwlock
// fail when several threads take it at the same moment?
//
// winpthreads sets up a rwlock initialized with PTHREAD_RWLOCK_INITIALIZER on
// its first lock (rwlock.c, rwlock_static_init). std::shared_mutex in
// libstdc++ holds such a rwlock when _GLIBCXX_USE_PTHREAD_RWLOCK_T is set,
// and ignores EINVAL from it. Each trial makes a fresh lock, releases THREADS
// threads together from a spin barrier, and has each take the lock once.
//
//   A. pthread_rwlock_rdlock on a fresh PTHREAD_RWLOCK_INITIALIZER lock:
//      return codes.
//   B. pthread_rwlock_wrlock, same: return codes, and how often two threads
//      were inside at once.
//   C. std::shared_mutex, lock(): how often two threads were inside at once.
//   D. as C, but the lock is taken and released once on the main thread
//      before the threads start (what patch 10 does): should be 0.
//
// Usage: rwlock-probe TRIALS THREADS
#include <pthread.h>

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <new>
#include <shared_mutex>
#include <string>
#include <thread>
#include <vector>

#define STR2(...) #__VA_ARGS__
#define STR(...) STR2(__VA_ARGS__)

namespace {

struct Counts {
    std::map<int, long> codes;  // return code -> count (A and B)
    long overlaps = 0;          // a thread found another inside (B, C, D)
    long trials = 0;
};

std::string CodeName(int c) {
    if (c == 0)
        return "0";
    if (c == EINVAL)
        return "EINVAL";
    if (c == EBUSY)
        return "EBUSY";
    if (c == EPERM)
        return "EPERM";
    if (c == EDEADLK)
        return "EDEADLK";
    if (c == EAGAIN)
        return "EAGAIN";
    return std::to_string(c);
}

// Releases n threads at once; each runs body(i) and records nothing itself.
template <typename Body>
void RunTogether(int n, Body body) {
    std::atomic<int> ready{0};
    std::atomic<bool> go{false};
    std::vector<std::thread> ts;
    ts.reserve(n);
    for (int i = 0; i < n; ++i) {
        ts.emplace_back([&, i] {
            ready.fetch_add(1);
            while (!go.load(std::memory_order_acquire)) {
            }
            body(i);
        });
    }
    while (ready.load() < n)
        std::this_thread::yield();
    go.store(true, std::memory_order_release);
    for (auto& t : ts)
        t.join();
}

// Spin briefly while inside, so that an overlap is seen.
void Dwell() {
    for (volatile int k = 0; k < 2000; ++k) {
    }
}

void Report(const char* name, const Counts& c, int threads) {
    std::printf("%s: %ld trials of %d threads, %ld lock calls\n", name, c.trials, threads, c.trials * threads);
    for (const auto& kv : c.codes)
        std::printf("    return %-8s %ld\n", CodeName(kv.first).c_str(), kv.second);
    std::printf("    trials with two threads inside at once: %ld\n", c.overlaps);
}

}  // namespace

int main(int argc, char** argv) {
    const long trials = argc > 1 ? std::atol(argv[1]) : 2000;
    const int threads = argc > 2 ? std::atoi(argv[2]) : 8;

    std::printf("compiler: %s\n", __VERSION__);
#ifdef __MINGW64_VERSION_STR
    std::printf("mingw-w64: %s\n", __MINGW64_VERSION_STR);
#endif
#ifdef _GLIBCXX_USE_PTHREAD_RWLOCK_T
    std::printf("_GLIBCXX_USE_PTHREAD_RWLOCK_T: %s\n", STR(_GLIBCXX_USE_PTHREAD_RWLOCK_T));
#else
    std::printf("_GLIBCXX_USE_PTHREAD_RWLOCK_T: not defined (std::shared_mutex does not use pthread_rwlock_t)\n");
#endif
#ifdef _GTHREAD_USE_MUTEX_TIMEDLOCK
    std::printf("_GTHREAD_USE_MUTEX_TIMEDLOCK: %s\n", STR(_GTHREAD_USE_MUTEX_TIMEDLOCK));
#else
    std::printf("_GTHREAD_USE_MUTEX_TIMEDLOCK: not defined\n");
#endif
#ifdef PTHREAD_RWLOCK_INITIALIZER
    std::printf("PTHREAD_RWLOCK_INITIALIZER: %s\n", STR(PTHREAD_RWLOCK_INITIALIZER));
#endif
#ifdef _GLIBCXX_ASSERTIONS
    std::printf("_GLIBCXX_ASSERTIONS: defined\n");
#endif
    std::printf("hardware threads: %u\n\n", std::thread::hardware_concurrency());
    std::fflush(stdout);

    // A and B: raw pthread rwlocks
    for (int write = 0; write <= 1; ++write) {
        Counts c;
        for (long t = 0; t < trials; ++t) {
            pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER;
            std::vector<int> rc(threads, -1);
            std::atomic<int> inside{0};
            std::atomic<bool> overlap{false};
            RunTogether(threads, [&](int i) {
                rc[i] = write ? pthread_rwlock_wrlock(&rw) : pthread_rwlock_rdlock(&rw);
                if (write) {
                    if (inside.fetch_add(1) != 0)
                        overlap = true;
                    Dwell();
                    inside.fetch_sub(1);
                }
                if (rc[i] == 0)
                    pthread_rwlock_unlock(&rw);
            });
            for (int i = 0; i < threads; ++i)
                ++c.codes[rc[i]];
            if (overlap)
                ++c.overlaps;
            ++c.trials;
            pthread_rwlock_destroy(&rw);
        }
        Report(write ? "B. pthread_rwlock_wrlock" : "A. pthread_rwlock_rdlock", c, threads);
        std::fflush(stdout);
    }

    // C and D: std::shared_mutex, fresh object per trial
    for (int warm = 0; warm <= 1; ++warm) {
        Counts c;
        for (long t = 0; t < trials; ++t) {
            alignas(std::shared_mutex) unsigned char buf[sizeof(std::shared_mutex)];
            auto* m = new (buf) std::shared_mutex;
            if (warm) {
                m->lock();
                m->unlock();
            }
            std::atomic<int> inside{0};
            std::atomic<bool> overlap{false};
            RunTogether(threads, [&](int) {
                std::unique_lock<std::shared_mutex> lk(*m);
                if (inside.fetch_add(1) != 0)
                    overlap = true;
                Dwell();
                inside.fetch_sub(1);
            });
            if (overlap)
                ++c.overlaps;
            ++c.trials;
            m->~shared_mutex();
        }
        Report(warm ? "D. std::shared_mutex, locked once before the threads start"
                    : "C. std::shared_mutex, first lock by the threads",
               c, threads);
        std::fflush(stdout);
    }
    return 0;
}
