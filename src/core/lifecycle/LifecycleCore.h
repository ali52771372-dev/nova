// LifecycleCore.h — Qt-free, header-only, C++17
//
// Core algorithms for the CASPIAN smart memory manager and Caspian-style
// app lifecycle. No Qt dependency so it can be unit-tested with plain g++ and
// so the same logic is shared by the QML-facing wrapper (AppLifecycle) and by
// a future shared daemon (caspiand).
//
// What this provides:
//   ProcFs            low-level /proc readers (meminfo, per-pid status/stat/oom)
//   ProcessTree       O(descendants) tree build + reverse-BFS kill (children first)
//   MemInfo           cached /proc/meminfo snapshot + drop_caches helper
//   ProcessSnapshot   per-pid memory/cpu/state sample
//   LeakDetector      per-pid RSS history + linear-regression leak classification
//   AppPriority       4-level importance (Foreground … Disposable)
//   MemoryPolicy      two-band hysteresis (warn/critical/safe), batch-kill until
//                     hysteresis, cache-drop before kill, never-kill / never-freeze
//   AppRegistry       pid<->appId map, state machine, SIGCHLD self-pipe reaper
//
// Design goals addressed (from the project audit):
//   * startDetached discarded its pid -> AppRegistry tracks pid<->appId.
//   * no SIGCHLD/waitpid -> zombies -> self-pipe reaper emits onExit.
//   * processTree scanned all of /proc -> reads /proc/<pid>/task/<tid>/children.
//   * kill was parent-first (orphaned children) -> reverse BFS (children first).
//   * one kill per 1.5s tick, no hysteresis -> batch kill until safe band reached.
//   * no leak detection -> LeakDetector slope classification.
//   * NOFREEZE exempted from freeze but not kill -> separate neverKill/neverFreeze.
#pragma once

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <signal.h>
#include <string>
#include <string_view>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

namespace caspian::lifecycle {

using Clock = std::chrono::steady_clock;
using Millis = std::chrono::milliseconds;

inline int64_t nowMs() {
    return std::chrono::duration_cast<Millis>(Clock::now().time_since_epoch()).count();
}

// ---------------------------------------------------------------------------
// String helpers (avoid bringing in Qt just for trimming)
// ---------------------------------------------------------------------------
inline std::string trim(std::string s) {
    const char* ws = " \t\r\n";
    auto a = s.find_first_not_of(ws);
    if (a == std::string::npos) return {};
    auto b = s.find_last_not_of(ws);
    return s.substr(a, b - a + 1);
}

inline std::vector<std::string> split(const std::string& s, char d) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == d) { out.push_back(cur); cur.clear(); }
        else cur.push_back(c);
    }
    out.push_back(cur);
    return out;
}

// Read a small procfs/sysfs file in one shot. Returns empty on failure.
inline std::string readFile(const std::string& path) {
    int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return {};
    std::string out;
    char buf[4096];
    for (;;) {
        ssize_t n = ::read(fd, buf, sizeof(buf));
        if (n > 0) out.append(buf, static_cast<size_t>(n));
        else if (n == 0) break;
        else { if (errno == EINTR) continue; break; }
    }
    ::close(fd);
    return out;
}

// Read one /proc/<pid>/status key value (e.g. "VmRSS:    1234 kB").
// Returns the integer in kB (caller knows units), or -1 if absent.
inline long statusKb(const std::string& statusText, std::string_view key) {
    // Lines look like "VmRSS:\t  1234 kB"
    std::string k{key};
    k += ":";
    auto pos = statusText.find(k);
    if (pos == std::string::npos) return -1;
    pos += k.size();
    // skip colon and whitespace already consumed; parse number
    const char* p = statusText.c_str() + pos;
    while (*p == ' ' || *p == '\t') ++p;
    char* end = nullptr;
    long v = std::strtol(p, &end, 10);
    if (end == p) return -1;
    return v;
}

// ---------------------------------------------------------------------------
// ProcFs — low-level /proc readers
// ---------------------------------------------------------------------------
namespace ProcFs {

struct MemInfo {
    long memTotalKb = 0;
    long memFreeKb = 0;
    long memAvailableKb = 0;
    long buffersKb = 0;
    long cachedKb = 0;
    long sReclaimableKb = 0;   // SReclaimable (slab reclaimable)
    long swapTotalKb = 0;
    long swapFreeKb = 0;
    long shmemKb = 0;
    bool  valid = false;
};

inline MemInfo readMemInfo() {
    MemInfo m;
    std::string t = readFile("/proc/meminfo");
    if (t.empty()) return m;
    auto take = [&](std::string_view key) -> long {
        long v = statusKb(t, key);  // statusKb works on any "key:  N kB" line
        return v;
    };
    m.memTotalKb     = take("MemTotal");
    m.memFreeKb      = take("MemFree");
    m.memAvailableKb = take("MemAvailable");
    m.buffersKb      = take("Buffers");
    m.cachedKb       = take("Cached");
    m.sReclaimableKb = take("SReclaimable");
    m.swapTotalKb    = take("SwapTotal");
    m.swapFreeKb     = take("SwapFree");
    m.shmemKb        = take("Shmem");
    m.valid = m.memTotalKb > 0;
    return m;
}

// Effective free = MemFree + Buffers + Cached + SReclaimable - Shmem
// (Shmem is counted inside Cached but is not reclaimable.) This is the most
// conservative "what could we free" estimate without dropping caches.
inline long reclaimableKb(const MemInfo& m) {
    if (!m.valid) return -1;
    long v = m.buffersKb + m.cachedKb + m.sReclaimableKb - m.shmemKb;
    return v < 0 ? 0 : v;
}

inline long availableKb(const MemInfo& m) {
    if (!m.valid) return -1;
    // Prefer MemAvailable (kernel's own estimate since 3.14); fall back.
    if (m.memAvailableKb > 0) return m.memAvailableKb;
    long v = m.memFreeKb + reclaimableKb(m);
    return v < 0 ? 0 : v;
}

inline long totalKb(const MemInfo& m) { return m.memTotalKb; }

// Drop clean page cache (and optionally slab). level: 1=pagecache, 2=slab, 3=both.
// Requires root / CAP_SYS_ADMIN; returns true on success.
inline bool dropCaches(int level) {
    if (level < 1 || level > 3) return false;
    int fd = ::open("/proc/sys/vm/drop_caches", O_WRONLY | O_CLOEXEC);
    if (fd < 0) return false;
    char c = char('0' + level);
    ssize_t n = ::write(fd, &c, 1);
    ::close(fd);
    return n == 1;
}

struct PidStat {
    std::string name;
    char  state = '?';        // 'R','S','D','Z','T','t','X'
    long  rssKb = -1;          // from /proc/<pid>/status VmRSS
    long  hwmKb = -1;          // VmHWM (peak)
    long  ppid  = -1;
    long  utime = 0;           // user jiffies
    long  stime = 0;           // kernel jiffies
    long  oomScore = -1;       // /proc/<pid>/oom_score
    int   oomScoreAdj = -1000; // /proc/<pid>/oom_score_adj
    bool  valid = false;
};

inline PidStat readPidStat(pid_t pid) {
    PidStat s;
    char path[64];
    std::snprintf(path, sizeof(path), "/proc/%d/status", static_cast<int>(pid));
    std::string st = readFile(path);
    if (!st.empty()) {
        s.rssKb = statusKb(st, "VmRSS");
        s.hwmKb = statusKb(st, "VmHWM");
        // State: line like "State:\tS (sleeping)"
        auto p = st.find("State:");
        if (p != std::string::npos) {
            const char* cp = st.c_str() + p + 6;
            while (*cp == ' ' || *cp == '\t') ++cp;
            if (*cp) s.state = *cp;
        }
        auto np = st.find("Name:");
        if (np != std::string::npos) {
            const char* cp = st.c_str() + np + 5;
            while (*cp == ' ' || *cp == '\t') ++cp;
            const char* eol = std::strchr(cp, '\n');
            s.name.assign(cp, eol ? static_cast<size_t>(eol - cp) : std::strlen(cp));
        }
        auto pp = st.find("PPid:");
        if (pp != std::string::npos) {
            const char* cp = st.c_str() + pp + 5;
            while (*cp == ' ' || *cp == '\t') ++cp;
            s.ppid = std::strtol(cp, nullptr, 10);
        }
    }
    std::snprintf(path, sizeof(path), "/proc/%d/stat", static_cast<int>(pid));
    std::string ss = readFile(path);
    if (!ss.empty()) {
        // /proc/<pid>/stat: pid (comm) state ppid ... utime stime ...
        // comm may contain spaces/parens; find last ')' first.
        auto rp = ss.rfind(')');
        if (rp != std::string::npos) {
            std::vector<std::string> rest = split(ss.substr(rp + 1), ' ');
            // indices after ')': [0]=state [1]=ppid [2]=pgrp ... [11]=utime [12]=stime
            if (rest.size() > 12) {
                if (s.state == '?') s.state = rest[0].empty() ? '?' : rest[0][0];
                if (s.ppid < 0) s.ppid = std::strtol(rest[1].c_str(), nullptr, 10);
                s.utime = std::strtol(rest[11].c_str(), nullptr, 10);
                s.stime = std::strtol(rest[12].c_str(), nullptr, 10);
            }
        }
    }
    std::snprintf(path, sizeof(path), "/proc/%d/oom_score", static_cast<int>(pid));
    std::string os = readFile(path);
    if (!os.empty()) s.oomScore = std::strtol(trim(os).c_str(), nullptr, 10);
    std::snprintf(path, sizeof(path), "/proc/%d/oom_score_adj", static_cast<int>(pid));
    std::string oa = readFile(path);
    if (!oa.empty()) s.oomScoreAdj = static_cast<int>(std::strtol(trim(oa).c_str(), nullptr, 10));
    s.valid = !st.empty();
    return s;
}

// Direct children of a pid. Tries the O(1) /proc/<pid>/task/<tid>/children
// file first (CONFIG_PROC_CHILDREN); falls back to a full /proc scan only on
// kernels that lack that file. Callers that need the whole descendant tree
// should use ProcessTree::descendants(), which builds the ppid map ONCE in the
// fallback case instead of re-scanning per node.
inline std::vector<pid_t> childrenOf(pid_t pid) {
    std::vector<pid_t> out;
    char path[80];
    std::snprintf(path, sizeof(path), "/proc/%d/task/%d/children",
                  static_cast<int>(pid), static_cast<int>(pid));
    std::string t = readFile(path);
    if (!t.empty()) {
        const char* p = t.c_str();
        while (*p) {
            char* end = nullptr;
            long v = std::strtol(p, &end, 10);
            if (end == p) break;
            out.push_back(static_cast<pid_t>(v));
            p = end;
        }
        return out;
    }
    // Fallback for this single pid: scan /proc for PPid == pid. (descendants()
    // avoids calling this per node by building a full map once.)
    DIR* d = ::opendir("/proc");
    if (!d) return out;
    struct dirent* e;
    while ((e = ::readdir(d)) != nullptr) {
        if (e->d_type != DT_DIR) continue;
        char* end = nullptr;
        long v = std::strtol(e->d_name, &end, 10);
        if (end == e->d_name) continue;
        PidStat s = readPidStat(static_cast<pid_t>(v));
        if (s.ppid == pid) out.push_back(static_cast<pid_t>(v));
    }
    ::closedir(d);
    return out;
}

// Whether the kernel exposes /proc/<pid>/task/<tid>/children. Checked once and
// cached: opening /proc/1/task/1/children succeeding means CONFIG_PROC_CHILDREN
// is on, and every pid will have the file.
inline bool childrenFileAvailable() {
    static int state = 0;  // 0 unknown, 1 yes, -1 no
    if (state) return state > 0;
    int fd = ::open("/proc/1/task/1/children", O_RDONLY | O_CLOEXEC);
    if (fd >= 0) { ::close(fd); state = 1; return true; }
    state = -1; return false;
}

// Read direct children via the O(1) file. Returns empty if the file is missing
// OR genuinely empty — callers should check childrenFileAvailable() first.
inline std::vector<pid_t> childrenFromFile(pid_t pid) {
    std::vector<pid_t> out;
    char path[80];
    std::snprintf(path, sizeof(path), "/proc/%d/task/%d/children",
                  static_cast<int>(pid), static_cast<int>(pid));
    std::string t = readFile(path);
    if (t.empty()) return out;
    const char* p = t.c_str();
    while (*p) {
        char* end = nullptr;
        long v = std::strtol(p, &end, 10);
        if (end == p) break;
        out.push_back(static_cast<pid_t>(v));
        p = end;
    }
    return out;
}

// Build a complete pid -> direct-children map in ONE /proc scan. Used by the
// fallback path of ProcessTree::descendants() so we never scan /proc per node.
inline std::unordered_map<pid_t, std::vector<pid_t>> buildPpidMap() {
    std::unordered_map<pid_t, std::vector<pid_t>> map;
    DIR* d = ::opendir("/proc");
    if (!d) return map;
    struct dirent* e;
    while ((e = ::readdir(d)) != nullptr) {
        if (e->d_type != DT_DIR) continue;
        char* end = nullptr;
        long v = std::strtol(e->d_name, &end, 10);
        if (end == e->d_name) continue;
        // Read only the PPid line via /proc/<pid>/stat (cheap, one open per pid).
        PidStat s = readPidStat(static_cast<pid_t>(v));
        if (s.ppid > 0) map[static_cast<pid_t>(s.ppid)].push_back(static_cast<pid_t>(v));
    }
    ::closedir(d);
    return map;
}

} // namespace ProcFs

// ---------------------------------------------------------------------------
// ProcessTree — build descendants and kill children-first (reverse BFS)
// ---------------------------------------------------------------------------
class ProcessTree {
public:
    // All descendants of pid (excluding pid itself), in children-first order
    // (so killing them in this order never orphans grandchildren).
    static std::vector<pid_t> descendants(pid_t root) {
        std::vector<pid_t> bfs;  // breadth-first (parents before children)
        if (ProcFs::childrenFileAvailable()) {
            // O(descendants) total, no full /proc scan.
            std::vector<pid_t> level = ProcFs::childrenFromFile(root);
            while (!level.empty()) {
                std::vector<pid_t> next;
                for (pid_t p : level) {
                    bfs.push_back(p);
                    auto kids = ProcFs::childrenFromFile(p);
                    next.insert(next.end(), kids.begin(), kids.end());
                }
                level = std::move(next);
            }
        } else {
            // Fallback: ONE /proc scan builds the full ppid->children map, then
            // BFS through it. O(N) total — never O(N) per node.
            auto map = ProcFs::buildPpidMap();
            auto it = map.find(root);
            std::vector<pid_t> level = (it != map.end()) ? it->second : std::vector<pid_t>{};
            while (!level.empty()) {
                std::vector<pid_t> next;
                for (pid_t p : level) {
                    bfs.push_back(p);
                    auto pit = map.find(p);
                    if (pit != map.end())
                        next.insert(next.end(), pit->second.begin(), pit->second.end());
                }
                level = std::move(next);
            }
        }
        // Reverse BFS => deepest first => children before their parents.
        std::reverse(bfs.begin(), bfs.end());
        return bfs;
    }

    // Kill the whole tree: children first, then root. Returns count signaled.
    // Use SIGSTOP/CONT for freeze/thaw, SIGTERM then SIGKILL for kill.
    static int signalTree(pid_t root, int sig) {
        auto order = descendants(root);
        int n = 0;
        for (pid_t p : order) { if (::kill(p, sig) == 0) ++n; }
        if (::kill(root, sig) == 0) ++n;
        return n;
    }

    // Polite kill: SIGTERM, wait up to graceMs, then SIGKILL for the tree.
    // Returns true if root died within the deadline.
    static bool terminateTree(pid_t root, int graceMs = 1500) {
        (void)signalTree(root, SIGTERM);
        if (waitFor(root, graceMs / 4)) return true;
        (void)signalTree(root, SIGKILL);
        return waitFor(root, graceMs);
    }

    // Wait (non-blocking poll) for a pid to exit. Does NOT reap (caller / SIGCHLD
    // handler reaps). Detects exit via /proc/<pid> disappearing.
    static bool waitFor(pid_t pid, int timeoutMs) {
        char path[32];
        std::snprintf(path, sizeof(path), "/proc/%d", static_cast<int>(pid));
        int waited = 0;
        const int step = 20;
        while (waited < timeoutMs) {
            if (::access(path, F_OK) != 0) return true;
            // EINTR-safe sleep
            struct timespec ts { 0, step * 1000000L };
            ::nanosleep(&ts, nullptr);
            waited += step;
        }
        return ::access(path, F_OK) != 0;
    }
};

// ---------------------------------------------------------------------------
// LeakDetector — per-pid RSS history + linear-regression classification
// ---------------------------------------------------------------------------
enum class LeakClass { Stable, LeakingSlow, LeakingFast };

inline const char* leakClassName(LeakClass c) {
    switch (c) {
        case LeakClass::Stable: return "stable";
        case LeakClass::LeakingSlow: return "leaking-slow";
        case LeakClass::LeakingFast: return "leaking-fast";
    }
    return "?";
}

class LeakDetector {
public:
    // Thresholds in KB/sec growth (slope of RSS vs time).
    void setThresholds(double slowKbPerSec, double fastKbPerSec) {
        slow_ = slowKbPerSec; fast_ = fastKbPerSec;
    }
    // Minimum samples before a verdict is issued, and the window in seconds.
    void setWindow(int minSamples, int windowSecs) {
        minSamples_ = std::max(2, minSamples);
        windowSecs_ = std::max(1, windowSecs);
    }

    // Record a sample. tMs is steady-clock ms; rssKb from VmRSS.
    void sample(pid_t pid, int64_t tMs, long rssKb) {
        if (rssKb < 0) return;
        std::lock_guard<std::mutex> g(mu_);
        auto& v = hist_[pid];
        v.push_back({tMs, rssKb});
        prune(v, tMs);
    }
    void forget(pid_t pid) {
        std::lock_guard<std::mutex> g(mu_);
        hist_.erase(pid);
    }

    // Classify: returns {class, slopeKbPerSec, samplesInWindow, r2}.
    struct Verdict { LeakClass cls = LeakClass::Stable; double slopeKbPerSec = 0; int samples = 0; double r2 = 1; };
    Verdict classify(pid_t pid) const {
        std::lock_guard<std::mutex> g(mu_);
        auto it = hist_.find(pid);
        if (it == hist_.end()) return {};
        const auto& v = it->second;
        if (static_cast<int>(v.size()) < minSamples_) return {LeakClass::Stable, 0, (int)v.size(), 1};
        // Linear regression y = rss, x = seconds since first sample.
        double x0 = v.front().tMs / 1000.0;
        int n = static_cast<int>(v.size());
        double sx = 0, sy = 0, sxx = 0, sxy = 0;
        for (const auto& p : v) {
            double x = p.tMs / 1000.0 - x0;
            double y = static_cast<double>(p.rssKb);
            sx += x; sy += y; sxx += x * x; sxy += x * y;
        }
        double denom = (n * sxx - sx * sx);
        double slope = denom != 0 ? (n * sxy - sx * sy) / denom : 0.0;
        // Goodness of fit (R^2). A bounded oscillation can have a small positive
        // regression slope but a poor linear fit; require a decent fit so that
        // sawtooth/garbage-collector oscillations are not misreported as leaks.
        double meanY = sy / n;
        double meanX = sx / n;
        double intercept = meanY - slope * meanX;
        double ssRes = 0, ssTot = 0;
        for (const auto& p : v) {
            double x = p.tMs / 1000.0 - x0;
            double y = static_cast<double>(p.rssKb);
            double pred = intercept + slope * x;
            ssRes += (y - pred) * (y - pred);
            ssTot += (y - meanY) * (y - meanY);
        }
        double r2 = (ssTot > 1e-9) ? (1.0 - ssRes / ssTot) : 1.0;
        if (r2 < 0) r2 = 0;
        // A monotonic leak has a high R^2; require >= 0.6 to call it a leak.
        LeakClass c = LeakClass::Stable;
        if (r2 >= 0.6) {
            if (slope >= fast_) c = LeakClass::LeakingFast;
            else if (slope >= slow_) c = LeakClass::LeakingSlow;
        }
        return {c, slope, n, r2};
    }

private:
    struct Pt { int64_t tMs; long rssKb; };
    void prune(std::vector<Pt>& v, int64_t nowMs) {
        int64_t cutoff = nowMs - windowSecs_ * 1000LL;
        while (!v.empty() && v.front().tMs < cutoff) v.erase(v.begin());
    }
    mutable std::mutex mu_;
    std::unordered_map<pid_t, std::vector<Pt>> hist_;
    double slow_ = 4.0;     // 4 KB/s ~ 240 KB/min sustained growth = "slow leak"
    double fast_ = 40.0;    // 40 KB/s ~ 2.4 MB/min = "fast leak"
    int minSamples_ = 4;
    int windowSecs_ = 60;
};

// ---------------------------------------------------------------------------
// AppPriority & app state
// ---------------------------------------------------------------------------
enum class AppPriority : int {
    Foreground          = 0,  // currently shown to the user — never freeze, never kill
    BackgroundImportant = 1,  // music, VoIP, navigation — may freeze, never kill
    BackgroundNormal    = 2,  // ordinary backgrounded app — may freeze, kill under pressure
    BackgroundDisposable= 3,  // cacheable / transient — first to kill
};
inline const char* priorityName(AppPriority p) {
    switch (p) {
        case AppPriority::Foreground: return "foreground";
        case AppPriority::BackgroundImportant: return "background-important";
        case AppPriority::BackgroundNormal: return "background-normal";
        case AppPriority::BackgroundDisposable: return "background-disposable";
    }
    return "?";
}

enum class AppState { Running, Suspended, Thawing, Dead };

struct AppRecord {
    std::string appId;
    pid_t pid = -1;
    AppPriority priority = AppPriority::BackgroundNormal;
    AppState state = AppState::Running;
    int64_t startedMs = 0;
    int64_t lastActiveMs = 0;     // last time it was foreground
    long rssKb = 0;               // last sampled RSS
    bool neverFreeze = false;     // user/system marked un-freezeable (music, VoIP)
    bool neverKill = false;       // user/system marked un-killable
};

// ---------------------------------------------------------------------------
// MemoryPolicy — two-band hysteresis, batch-kill, cache-drop-before-kill
// ---------------------------------------------------------------------------
class MemoryPolicy {
public:
    // Percent of total RAM. Defaults tuned for a 512 MB device.
    void setBands(int warnPct, int criticalPct, int safePct) {
        warnPct_ = clamp(warnPct, 1, 90);
        critPct_ = clamp(criticalPct, 1, warnPct_);
        safePct_ = clamp(safePct, warnPct_, 95);
    }
    int warnPct() const { return warnPct_; }
    int criticalPct() const { return critPct_; }
    int safePct() const { return safePct_; }

    enum class Pressure { None, Warn, Critical };

    Pressure classify(const ProcFs::MemInfo& m) const {
        long total = ProcFs::totalKb(m);
        long avail = ProcFs::availableKb(m);
        if (total <= 0 || avail < 0) return Pressure::None;
        int pct = static_cast<int>((avail * 100) / total);
        if (pct < critPct_) return Pressure::Critical;
        if (pct < warnPct_) return Pressure::Warn;
        return Pressure::None;
    }

    // A candidate kill target (snapshot of what the policy needs from the registry).
    struct Candidate {
        pid_t pid = -1;
        std::string appId;
        AppPriority priority = AppPriority::BackgroundNormal;
        int64_t lastActiveMs = 0;
        long rssKb = 0;
        bool neverKill = false;
    };

    // Decide what to do given current memory and the set of running apps.
    // Returns an ordered action plan. The caller executes actions[0..n] in order
    // and stops when pressure is relieved (re-classify after each kill).
    enum class Action { DropCaches, FreezeBackground, Kill };
    struct Step { Action action; pid_t pid = -1; std::string appId; std::string reason; };

    // Pick the single best victim among candidates (lowest priority first, then
    // least-recently-active). Honors neverKill. Returns empty if none killable.
    static std::optional<Candidate> pickVictim(const std::vector<Candidate>& apps) {
        const Candidate* best = nullptr;
        for (const auto& a : apps) {
            if (a.neverKill) continue;
            if (a.priority == AppPriority::Foreground) continue;  // never kill foreground
            if (best == nullptr) { best = &a; continue; }
            // Higher enum value = more disposable.
            if (static_cast<int>(a.priority) > static_cast<int>(best->priority)) best = &a;
            else if (static_cast<int>(a.priority) == static_cast<int>(best->priority)
                     && a.lastActiveMs < best->lastActiveMs) best = &a;
        }
        if (!best) return std::nullopt;
        return *best;
    }

    // Build a kill plan: victims in kill order, projected to relieve pressure.
    // Stops adding once projected freed RSS brings available% >= safePct_.
    // ONLY acts under Critical pressure — the Warn band freezes/drops caches
    // but never kills (killing on Warn would thrash under ordinary load).
    std::vector<Candidate> killPlan(const ProcFs::MemInfo& m,
                                    const std::vector<Candidate>& apps) const {
        std::vector<Candidate> plan;
        if (classify(m) != Pressure::Critical) return plan;
        long total = ProcFs::totalKb(m);
        long avail = ProcFs::availableKb(m);
        if (total <= 0 || avail < 0) return plan;
        long target = static_cast<long>(static_cast<long long>(safePct_) * total / 100);
        long need = target - avail;
        if (need <= 0) return plan;

        // Sort a copy: most disposable first, then LRU.
        std::vector<Candidate> sorted = apps;
        std::sort(sorted.begin(), sorted.end(), [](const Candidate& a, const Candidate& b) {
            if (a.priority != b.priority)
                return static_cast<int>(a.priority) > static_cast<int>(b.priority);
            return a.lastActiveMs < b.lastActiveMs;
        });
        long freed = 0;
        for (const auto& a : sorted) {
            if (a.neverKill) continue;
            if (a.priority == AppPriority::Foreground) continue;
            if (freed >= need) break;
            plan.push_back(a);
            freed += a.rssKb;
        }
        return plan;
    }

private:
    static int clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
    int warnPct_ = 20;   // below 20% free: start shedding (freeze + drop caches)
    int critPct_ = 8;    // below 8% free: kill background apps
    int safePct_ = 25;   // kill until 25% free (hysteresis band)
};

// ---------------------------------------------------------------------------
// DeviceProfile — the memory bands a given RAM size should use.
//
// Available-memory percentages mean different things at different sizes: a 20%
// floor is 102 MB on a 512 MB board (the difference between alive and OOM) and
// 410 MB on a 2 GB phone (so low that the kernel starts thrashing first). One
// pure function so the numbers are testable and the shell, the daemon and the
// tests all agree.
// ---------------------------------------------------------------------------
struct MemoryProfile {
    int warnPct = 15;
    int criticalPct = 7;
    int safePct = 20;
    int freezeDelayMs = 12000;
    const char* name = "standard";
};

inline MemoryProfile profileForTotalMb(qint64 totalMb)
{
    MemoryProfile p;
    if (totalMb > 0 && totalMb <= 900) {
        p.warnPct = 20; p.criticalPct = 8; p.safePct = 25;
        p.freezeDelayMs = 4000; p.name = "512 MB";
    } else if (totalMb > 0 && totalMb <= 2560) {
        p.warnPct = 15; p.criticalPct = 7; p.safePct = 20;
        p.freezeDelayMs = 12000; p.name = "2 GB";
    } else if (totalMb <= 0) {
        // unknown: behave like a mid-range device rather than guessing low
        p.warnPct = 15; p.criticalPct = 7; p.safePct = 20;
        p.freezeDelayMs = 12000; p.name = "standard";
    } else {
        p.warnPct = 12; p.criticalPct = 5; p.safePct = 15;
        p.freezeDelayMs = 20000; p.name = "standard";
    }
    return p;
}

// ---------------------------------------------------------------------------
// AppRegistry — pid<->appId map + SIGCHLD self-pipe reaper
// ---------------------------------------------------------------------------
class AppRegistry {
public:
    using ExitCb = std::function<void(pid_t, const std::string& appId, int code, bool crashed)>;

    // Install the SIGCHLD self-pipe reaper. Call once at startup. Idempotent.
    void installReaper() {
        std::lock_guard<std::mutex> g(mu_);
        if (installed_) return;
        if (::pipe(pipe_) < 0) { pipe_[0] = pipe_[1] = -1; return; }
        for (int i = 0; i < 2; ++i) {
            ::fcntl(pipe_[i], F_SETFD, FD_CLOEXEC);
            ::fcntl(pipe_[i], F_SETFL, ::fcntl(pipe_[i], F_GETFL) | O_NONBLOCK);
        }
        instance_ = this;
        struct sigaction sa{};
        sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
        sa.sa_handler = &AppRegistry::sigchld;
        ::sigemptyset(&sa.sa_mask);
        ::sigaction(SIGCHLD, &sa, &oldSa_);
        installed_ = true;
    }

    ~AppRegistry() {
        if (installed_) {
            ::sigaction(SIGCHLD, &oldSa_, nullptr);
            instance_ = nullptr;
            if (pipe_[0] >= 0) ::close(pipe_[0]);
            if (pipe_[1] >= 0) ::close(pipe_[1]);
        }
    }

    void setExitCallback(ExitCb cb) { exit_ = std::move(cb); }

    // Register a running app. Re-registering the same appId (e.g. when the
    // Wayland surface arrives with the real pid after a wrapper launched it)
    // updates the pid and clears any stale old-pid entry.
    void registerApp(const std::string& appId, pid_t pid, AppPriority p) {
        std::lock_guard<std::mutex> g(mu_);
        auto prev = byApp_.find(appId);
        if (prev != byApp_.end() && prev->second != pid)
            byPid_.erase(prev->second);   // drop stale old-pid record
        AppRecord r;
        r.appId = appId; r.pid = pid; r.priority = p;
        r.state = AppState::Running;
        r.startedMs = nowMs(); r.lastActiveMs = r.startedMs;
        byPid_[pid] = r;
        byApp_[appId] = pid;
    }
    void unregisterApp(const std::string& appId) {
        std::lock_guard<std::mutex> g(mu_);
        auto it = byApp_.find(appId);
        if (it == byApp_.end()) return;
        pid_t pid = it->second;
        byPid_.erase(pid);
        byApp_.erase(it);
    }

    std::optional<AppRecord> byPid(pid_t pid) const {
        std::lock_guard<std::mutex> g(mu_);
        auto it = byPid_.find(pid);
        if (it == byPid_.end()) return std::nullopt;
        return it->second;
    }
    std::optional<AppRecord> byApp(const std::string& appId) const {
        std::lock_guard<std::mutex> g(mu_);
        auto it = byApp_.find(appId);
        if (it == byApp_.end()) return std::nullopt;
        auto rit = byPid_.find(it->second);
        if (rit == byPid_.end()) return std::nullopt;
        return rit->second;
    }

    void setForeground(const std::string& appId) {
        std::lock_guard<std::mutex> g(mu_);
        auto it = byApp_.find(appId);
        if (it == byApp_.end()) return;
        auto& r = byPid_[it->second];
        r.priority = AppPriority::Foreground;
        r.state = AppState::Running;
        r.lastActiveMs = nowMs();
    }
    void setBackground(const std::string& appId, AppPriority p = AppPriority::BackgroundNormal) {
        std::lock_guard<std::mutex> g(mu_);
        auto it = byApp_.find(appId);
        if (it == byApp_.end()) return;
        auto& r = byPid_[it->second];
        if (r.priority == AppPriority::Foreground) r.priority = p;
        r.lastActiveMs = nowMs();
    }
    void setNeverKill(const std::string& appId, bool v) { mutate(appId, [&](AppRecord& r){ r.neverKill = v; }); }
    void setNeverFreeze(const std::string& appId, bool v) { mutate(appId, [&](AppRecord& r){ r.neverFreeze = v; }); }
    void setRss(const std::string& appId, long rssKb) { mutate(appId, [&](AppRecord& r){ r.rssKb = rssKb; }); }

    // Freeze (SIGSTOP) or thaw (SIGCONT) an app's whole process tree.
    bool freeze(const std::string& appId, bool on) {
        auto rec = byApp(appId);
        if (!rec) return false;
        if (on && rec->neverFreeze) return false;
        int sig = on ? SIGSTOP : SIGCONT;
        int n = ProcessTree::signalTree(rec->pid, sig);
        mutate(appId, [&](AppRecord& r){ r.state = on ? AppState::Suspended : AppState::Running; });
        return n > 0;
    }

    // Kill an app's tree. polite = SIGTERM-then-SIGKILL; immediate = SIGKILL.
    bool kill(const std::string& appId, bool polite = true) {
        auto rec = byApp(appId);
        if (!rec) return false;
        bool ok = polite ? ProcessTree::terminateTree(rec->pid)
                         : (ProcessTree::signalTree(rec->pid, SIGKILL) > 0);
        return ok;
    }

    // Snapshot of all running apps, for the policy engine.
    std::vector<MemoryPolicy::Candidate> candidates() const {
        std::lock_guard<std::mutex> g(mu_);
        std::vector<MemoryPolicy::Candidate> out;
        out.reserve(byPid_.size());
        for (const auto& kv : byPid_) {
            const AppRecord& r = kv.second;
            MemoryPolicy::Candidate c;
            c.pid = r.pid; c.appId = r.appId; c.priority = r.priority;
            c.lastActiveMs = r.lastActiveMs; c.rssKb = r.rssKb;
            c.neverKill = r.neverKill || r.priority == AppPriority::Foreground;
            out.push_back(c);
        }
        return out;
    }

    // Drain the SIGCHLD self-pipe and reap exited children, emitting exit
    // callbacks. Call this from the UI thread's event loop tick (or a socket
    // notifier). Returns number of children reaped.
    int reap() {
        // Drain the pipe (write side writes one byte per SIGCHLD).
        char buf[256];
        ssize_t n;
        int reaped = 0;
        while ((n = ::read(pipe_[0], buf, sizeof(buf))) > 0) {
            for (ssize_t i = 0; i < n; ++i) {
                // Reap one child per byte; loop waitpid NOHANG to catch any
                // that arrived between writes too.
                for (;;) {
                    int status = 0;
                    pid_t pid = ::waitpid(-1, &status, WNOHANG);
                    if (pid <= 0) break;
                    reaped += emitExit(pid, status);
                }
            }
        }
        // Also drain any stragglers.
        for (;;) {
            int status = 0;
            pid_t pid = ::waitpid(-1, &status, WNOHANG);
            if (pid <= 0) break;
            reaped += emitExit(pid, status);
        }
        return reaped;
    }

    // Read end of the SIGCHLD self-pipe, for wiring a QSocketNotifier (or
    // poll/epoll) so reaping is event-driven instead of polled. -1 if the
    // reaper is not installed.
    int reapPipeFd() const { return pipe_[0]; }

private:
    static void sigchld(int) {
        if (!instance_) return;
        char c = 1;
        // write() is async-signal-safe; ignore errors (EAGAIN/EPIPE).
        ssize_t r = ::write(instance_->pipe_[1], &c, 1);
        (void)r;
    }
    void mutate(const std::string& appId, std::function<void(AppRecord&)> f) {
        std::lock_guard<std::mutex> g(mu_);
        auto it = byApp_.find(appId);
        if (it == byApp_.end()) return;
        auto rit = byPid_.find(it->second);
        if (rit != byPid_.end()) f(rit->second);
    }
    int emitExit(pid_t pid, int status) {
        std::string appId;
        bool crashed = false;
        int code = 0;
        if (WIFEXITED(status)) { code = WEXITSTATUS(status); crashed = (code != 0 && code != -1); }
        else if (WIFSIGNALED(status)) { code = -WTERMSIG(status); crashed = true; }
        {
            std::lock_guard<std::mutex> g(mu_);
            auto it = byPid_.find(pid);
            if (it != byPid_.end()) {
                appId = it->second.appId;
                byApp_.erase(appId);
                byPid_.erase(it);
            }
        }
        if (exit_) exit_(pid, appId, code, crashed);
        return appId.empty() ? 0 : 1;
    }
    bool installed_ = false;
    int pipe_[2] = {-1, -1};
    struct sigaction oldSa_{};
    static AppRegistry* instance_;
    mutable std::mutex mu_;
    std::unordered_map<pid_t, AppRecord> byPid_;
    std::unordered_map<std::string, pid_t> byApp_;
    ExitCb exit_;
};

inline AppRegistry* AppRegistry::instance_ = nullptr;

} // namespace caspian::lifecycle
