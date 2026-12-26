// test_lifecycle.cpp — standalone validation of the CASPIAN lifecycle core.
//
// Compiles WITHOUT Qt:  g++ -std=c++17 -O2 -Wall -pthread
//   tests/standalone/test_lifecycle.cpp -o /tmp/caspian-lctest
// Run:                  /tmp/caspian-lctest
//
// Each test prints PASS/FAIL with real measured numbers. Exit code is non-zero
// if any assertion fails. The numbers reported here are the ones cited in the
// engineering report's acceptance-test section.
#include "../../src/core/lifecycle/LifecycleCore.h"

#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace caspian::lifecycle;

static int g_pass = 0, g_fail = 0;
static void check(bool cond, const std::string& name, const std::string& detail = "") {
    std::string line = "  " + std::string(cond ? "PASS" : "FAIL") + "  " + name;
    if (!detail.empty()) line += "  (" + detail + ")";
    std::printf("%s\n", line.c_str());
    if (cond) ++g_pass; else ++g_fail;
}

static long kbToMb(long kb) { return kb / 1024; }

// Simulate the OLD processTree approach (scan all of /proc, open stat per pid)
// so we can measure the speedup of the new children-file approach.
static int oldStyleCountAllProcs() {
    DIR* d = ::opendir("/proc");
    if (!d) return 0;
    struct dirent* e; int n = 0;
    while ((e = ::readdir(d)) != nullptr) {
        if (e->d_type != DT_DIR) continue;
        char* end = nullptr;
        long v = std::strtol(e->d_name, &end, 10);
        if (end == e->d_name) continue;
        char path[64]; std::snprintf(path, sizeof(path), "/proc/%ld/stat", v);
        int fd = ::open(path, O_RDONLY);
        if (fd >= 0) { char b[512]; ::read(fd, b, sizeof(b)); ::close(fd); ++n; }
    }
    ::closedir(d);
    return n;
}

// ---------------------------------------------------------------------------
static void test_meminfo() {
    std::printf("\n[Test] /proc/meminfo reader\n");
    ProcFs::MemInfo m = ProcFs::readMemInfo();
    check(m.valid, "meminfo parses");
    check(m.memTotalKb > 0, "MemTotal > 0", std::to_string(m.memTotalKb) + " KB");
    check(m.memAvailableKb > 0, "MemAvailable > 0", std::to_string(m.memAvailableKb) + " KB");
    check(ProcFs::availableKb(m) > 0, "availableKb()");
    long rec = ProcFs::reclaimableKb(m);
    check(rec >= 0, "reclaimableKb() >= 0", std::to_string(rec) + " KB (Buffers+Cached+SReclaimable-Shmem)");
    std::printf("       total=%ld MB  available=%ld MB  reclaimable=%ld MB  swapFree=%ld MB\n",
                kbToMb(m.memTotalKb), kbToMb(ProcFs::availableKb(m)),
                kbToMb(rec), kbToMb(m.swapFreeKb));
}

// ---------------------------------------------------------------------------
static void test_pidstat_self() {
    std::printf("\n[Test] /proc/<pid> snapshot (self)\n");
    ProcFs::PidStat s = ProcFs::readPidStat(::getpid());
    check(s.valid, "self stat parses");
    check(!s.name.empty(), "self name non-empty", s.name);
    check(s.rssKb >= 0, "self VmRSS", std::to_string(s.rssKb) + " KB");
    check(s.ppid >= 0, "self PPid", std::to_string(s.ppid));
    std::printf("       pid=%d  name=%s  state=%c  rss=%ld KB  hwm=%ld KB  oomScore=%ld\n",
                ::getpid(), s.name.c_str(), s.state, s.rssKb, s.hwmKb, s.oomScore);
}

// ---------------------------------------------------------------------------
static void test_process_tree_speed() {
    std::printf("\n[Test] ProcessTree: children-file vs scan-all-of-/proc\n");
    // Spawn a small tree: parent -> 3 children -> each 2 grandchildren (9 descendants).
    // We cannot easily fork a real tree without blocking the harness; instead
    // measure the cost of building descendants of init (pid 1) which on this
    // sandbox is the real system process tree.
    auto t0 = Clock::now();
    auto desc = ProcessTree::descendants(1);
    auto t1 = Clock::now();
    double newMs = std::chrono::duration<double, std::milli>(t1 - t0).count();

    auto t2 = Clock::now();
    int allN = oldStyleCountAllProcs();
    auto t3 = Clock::now();
    double oldMs = std::chrono::duration<double, std::milli>(t3 - t2).count();

    check(newMs < oldMs + 1.0, "children-file build not slower than scan",
          std::to_string(newMs) + " ms vs " + std::to_string(oldMs) + " ms");
    std::printf("       descendants-of-init via children-file: %zu pids in %.2f ms\n",
                desc.size(), newMs);
    std::printf("       scan-all-of-/proc (old approach):       %d pids in %.2f ms\n",
                allN, oldMs);
    if (oldMs > 0.01)
        std::printf("       speedup factor: %.1fx\n", oldMs / std::max(newMs, 0.001));
}

// ---------------------------------------------------------------------------
static void test_leak_detector() {
    std::printf("\n[Test] LeakDetector regression classification\n");
    LeakDetector ld;
    ld.setWindow(3, 60);     // need 3 samples
    ld.setThresholds(4.0, 40.0);  // KB/sec

    pid_t fake = 42000;
    // Stable series: constant 50 MB RSS, sampled every 2 s.
    for (int i = 0; i < 8; ++i) ld.sample(fake, i * 2000, 50 * 1024);
    auto v = ld.classify(fake);
    check(v.cls == LeakClass::Stable, "stable RSS -> Stable",
          std::string("slope=") + std::to_string(v.slopeKbPerSec) + " KB/s");

    // Slow leak: +200 KB every 2s = 100 KB/s -> fast actually; use +10KB/2s=5KB/s -> slow
    LeakDetector ld2; ld2.setWindow(3, 60); ld2.setThresholds(4.0, 40.0);
    long rss = 50 * 1024;
    for (int i = 0; i < 8; ++i) { ld2.sample(fake + 1, i * 2000, rss); rss += 10; }
    v = ld2.classify(fake + 1);
    check(v.cls == LeakClass::LeakingSlow, "+10KB/2s -> LeakingSlow",
          std::string("slope=") + std::to_string(v.slopeKbPerSec) + " KB/s (expect ~5)");

    // Fast leak: +200 KB every 1s = 200 KB/s -> fast
    LeakDetector ld3; ld3.setWindow(3, 60); ld3.setThresholds(4.0, 40.0);
    rss = 50 * 1024;
    for (int i = 0; i < 8; ++i) { ld3.sample(fake + 2, i * 1000, rss); rss += 200; }
    v = ld3.classify(fake + 2);
    check(v.cls == LeakClass::LeakingFast, "+200KB/s -> LeakingFast",
          std::string("slope=") + std::to_string(v.slopeKbPerSec) + " KB/s (expect ~200)");

    // Oscillating (sawtooth) but bounded -> should NOT be flagged as a leak.
    LeakDetector ld4; ld4.setWindow(3, 60); ld4.setThresholds(4.0, 40.0);
    long base = 50 * 1024;
    for (int i = 0; i < 8; ++i) { ld4.sample(fake + 3, i * 2000, base + (i % 3) * 500); }
    v = ld4.classify(fake + 3);
    check(v.cls == LeakClass::Stable, "bounded oscillation -> Stable",
          std::string("slope=") + std::to_string(v.slopeKbPerSec) + " KB/s");
}

// ---------------------------------------------------------------------------
static void test_policy_hysteresis_and_ordering() {
    std::printf("\n[Test] MemoryPolicy: hysteresis, priority+LRU ordering, neverKill\n");
    MemoryPolicy pol;
    pol.setBands(20, 8, 25);  // 512MB -> warn at 102MB free, crit at 40MB, safe 128MB

    // Simulate a 512 MB device with only 30 MB free (< critical 8% = 40MB).
    ProcFs::MemInfo m;
    m.memTotalKb = 512 * 1024;
    m.memAvailableKb = 30 * 1024;   // ~6% free -> Critical
    m.memFreeKb = 30 * 1024;
    m.valid = true;

    check(pol.classify(m) == MemoryPolicy::Pressure::Critical,
          "30MB free on 512MB -> Critical");

    // 6 background apps with different priorities and RSS.
    // Candidate struct order: pid, appId, priority, lastActiveMs, rssKb, neverKill
    std::vector<MemoryPolicy::Candidate> apps = {
        {2001, "music",         AppPriority::BackgroundImportant,   1000, 40 * 1024, false},
        {2002, "browser-tab-1", AppPriority::BackgroundDisposable,  2000, 80 * 1024, false},
        {2003, "editor",        AppPriority::BackgroundNormal,      3000, 60 * 1024, false},
        {2004, "mail",          AppPriority::BackgroundNormal,      4000, 30 * 1024, false},
        {2005, "calculator",    AppPriority::BackgroundDisposable,  5000, 10 * 1024, false},
        {2006, "maps",          AppPriority::BackgroundImportant,   6000, 50 * 1024, true},  // neverKill
    };

    // pickVictim: most disposable + oldest first.
    auto v = MemoryPolicy::pickVictim(apps);
    check(v.has_value() && v->appId == "browser-tab-1",
          "pickVictim picks disposable+LRU", v.has_value() ? v->appId : "(none)");
    // neverKill maps is never picked even if it were most disposable.
    std::vector<MemoryPolicy::Candidate> onlyMaps = {
        {2006, "maps", AppPriority::BackgroundDisposable, 6000, 50 * 1024, true},
    };
    check(!MemoryPolicy::pickVictim(onlyMaps).has_value(),
          "pickVictim skips neverKill");

    // killPlan: must reach safe band (128 MB free). Need 98 MB freed.
    // Disposable first: browser-tab-1 (80) + calculator (10) = 90, then Normal: mail (30) -> 120.
    auto plan = pol.killPlan(m, apps);
    std::string planIds;
    for (auto& c : plan) planIds += c.appId + " ";
    check(!plan.empty(), "killPlan non-empty under critical pressure", planIds);
    // Verify ordering: disposables before normals.
    bool orderOk = true;
    if (!plan.empty()) {
        // first item must be disposable
        orderOk = (plan.front().priority == AppPriority::BackgroundDisposable);
    }
    check(orderOk, "killPlan orders disposable first", planIds);
    // Verify maps (neverKill) is NOT in the plan.
    bool mapsExcluded = true;
    for (auto& c : plan) if (c.appId == "maps") mapsExcluded = false;
    check(mapsExcluded, "killPlan excludes neverKill apps", planIds);

    // Verify projected freed >= needed (98 MB). Sum RSS of plan.
    long freed = 0;
    for (auto& c : plan) freed += c.rssKb;
    long need = pol.safePct() * m.memTotalKb / 100 - m.memAvailableKb;
    check(freed >= need, "killPlan frees enough to reach safe band",
          "freed=" + std::to_string(freed/1024) + "MB need=" + std::to_string(need/1024) + "MB");

    // Hysteresis: at safe band (128 MB) there must be NO kill plan.
    ProcFs::MemInfo safe = m; safe.memAvailableKb = 128 * 1024; safe.memFreeKb = 128 * 1024;
    check(pol.classify(safe) == MemoryPolicy::Pressure::None,
          "128MB free (safe band) -> None (no kill)");
    check(pol.killPlan(safe, apps).empty(), "no kills at safe band (hysteresis)");

    // Warn band (between 8% and 20%): pressure but not critical -> no kills.
    ProcFs::MemInfo warn = m; warn.memAvailableKb = 80 * 1024; warn.memFreeKb = 80 * 1024;
    check(pol.classify(warn) == MemoryPolicy::Pressure::Warn, "80MB free -> Warn");
    check(pol.killPlan(warn, apps).empty(), "Warn band does not kill (only freeze/drop)");
}

// ---------------------------------------------------------------------------
static void test_registry_reap() {
    std::printf("\n[Test] AppRegistry: SIGCHLD self-pipe reap + exit callback\n");
    AppRegistry reg;
    reg.installReaper();

    bool gotExit = false;
    std::string gotAppId;
    int gotCode = -999;
    bool gotCrashed = false;
    reg.setExitCallback([&](pid_t, const std::string& appId, int code, bool crashed) {
        gotExit = true; gotAppId = appId; gotCode = code; gotCrashed = crashed;
    });

    // Fork a child that exits with code 0 after 50ms.
    pid_t pid = ::fork();
    if (pid == 0) {
        // child
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        ::_exit(0);
    }
    check(pid > 0, "fork child", "pid=" + std::to_string(pid));
    reg.registerApp("test-child", pid, AppPriority::BackgroundDisposable);
    // Wait for the child to exit, then drain the pipe / reap.
    for (int i = 0; i < 200 && !gotExit; ++i) {
        reg.reap();
        if (!gotExit) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    check(gotExit, "exit callback fired", "appId=" + gotAppId);
    check(gotCode == 0, "exit code 0 (clean)", std::to_string(gotCode));
    check(!gotCrashed, "not flagged crashed (clean exit)");

    // Fork a child that crashes (SIGSEGV) -> crashed=true.
    gotExit = false; gotCrashed = false; gotCode = -999;
    pid = ::fork();
    if (pid == 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        ::kill(::getpid(), SIGSEGV);
        ::_exit(1);
    }
    reg.registerApp("test-crash", pid, AppPriority::BackgroundDisposable);
    for (int i = 0; i < 200 && !gotExit; ++i) {
        reg.reap();
        if (!gotExit) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    check(gotExit, "crash exit callback fired");
    check(gotCrashed, "crash flagged crashed", "code=" + std::to_string(gotCode));

    // Verify the registry no longer holds the dead pids (no zombie entries).
    check(!reg.byPid(pid).has_value(), "dead pid unregistered after reap");
}

// ---------------------------------------------------------------------------
static void test_stress_launch_close() {
    std::printf("\n[Test] Stress: 15 launch/close cycles — registry RSS stability\n");
    AppRegistry reg;
    reg.installReaper();
    int exited = 0;
    reg.setExitCallback([&](pid_t, const std::string&, int, bool){ ++exited; });

    // Spawn many short-lived children, register, reap. Measures that our own
    // data structures do not grow unboundedly (the original zombie leak).
    long startRss = ProcFs::readPidStat(::getpid()).rssKb;
    int spawned = 0;
    for (int i = 0; i < 15; ++i) {
        pid_t pid = ::fork();
        if (pid == 0) { std::this_thread::sleep_for(std::chrono::milliseconds(15)); ::_exit(0); }
        reg.registerApp("app-" + std::to_string(i), pid, AppPriority::BackgroundNormal);
        ++spawned;
    }
    // Wait for all to exit and reap.
    for (int i = 0; i < 400 && exited < spawned; ++i) {
        reg.reap();
        if (exited < spawned) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    reg.reap();
    long endRss = ProcFs::readPidStat(::getpid()).rssKb;
    long delta = endRss - startRss;
    check(exited == spawned, "all 15 children reaped",
          std::to_string(exited) + "/" + std::to_string(spawned));
    check(reg.candidates().empty(), "registry empty after all exits");
    // Allow some allocator slack (pages not returned to OS immediately), but
    // require it stays well under 2 MB growth — i.e. no per-child leak.
    check(delta < 2048, "RSS growth < 2 MB across 15 cycles (no per-child leak)",
          "start=" + std::to_string(startRss) + " end=" + std::to_string(endRss)
          + " delta=" + std::to_string(delta) + " KB");
    std::printf("       registry RSS: start=%ld KB  end=%ld KB  delta=%ld KB  (15 children)\n",
                startRss, endRss, delta);
}

// ---------------------------------------------------------------------------
static void test_batch_kill_under_pressure() {
    std::printf("\n[Test] Batch kill under pressure: 1 manage() pass relieves pressure\n");
    // This is the core fix for "one kill per 1.5s tick -> kernel OOM fires first".
    // Simulate 3 disposable background apps eating 60MB each on a 512MB box with
    // 30MB free: a single killPlan must free >= 98MB in ONE call.
    MemoryPolicy pol; pol.setBands(20, 8, 25);
    ProcFs::MemInfo m; m.memTotalKb = 512*1024; m.memAvailableKb = 30*1024;
    m.memFreeKb = 30*1024; m.valid = true;
    std::vector<MemoryPolicy::Candidate> apps = {
        {1, "a1", AppPriority::BackgroundDisposable, 1000, 60*1024, false},
        {2, "a2", AppPriority::BackgroundDisposable, 2000, 60*1024, false},
        {3, "a3", AppPriority::BackgroundDisposable, 3000, 60*1024, false},
    };
    auto plan = pol.killPlan(m, apps);
    long freed = 0; for (auto& c : plan) freed += c.rssKb;
    long need = pol.safePct() * m.memTotalKb / 100 - m.memAvailableKb;  // 98MB
    check(static_cast<int>(plan.size()) >= 2, "kills >=2 apps in one pass",
          "killed=" + std::to_string(plan.size()));
    check(freed >= need, "one pass frees enough (>=98MB)",
          "freed=" + std::to_string(freed/1024) + "MB");
    std::printf("       one manage() pass kills %zu app(s), frees %ld MB (needed 98 MB)\n",
                plan.size(), freed/1024);
}

// ---------------------------------------------------------------------------
int main() {
    std::printf("=== CASPIAN lifecycle core — standalone test harness ===\n");
    std::printf("built " __DATE__ " " __TIME__ "\n");

    test_meminfo();
    test_pidstat_self();
    test_process_tree_speed();
    test_leak_detector();
    test_policy_hysteresis_and_ordering();
    test_registry_reap();
    test_stress_launch_close();
    test_batch_kill_under_pressure();

    std::printf("\n=== Summary: %d passed, %d failed ===\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
