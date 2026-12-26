/* caspian-compress PID - push the memory of a (stopped) app and all its child
 * processes into compressed swap (zram). Pages come back on their own when the
 * app touches them again. Needs root; run through doas, and then it only
 * accepts processes that belong to the user who called it. */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/uio.h>
#include <unistd.h>

#ifndef SYS_pidfd_open
#define SYS_pidfd_open 434
#endif
#ifndef SYS_process_madvise
#define SYS_process_madvise 440
#endif
#ifndef MADV_PAGEOUT
#define MADV_PAGEOUT 21
#endif

#define MAX_PROCS 256
#define BATCH 512

static pid_t parent_of(pid_t pid)
{
    char path[64], buf[512];
    snprintf(path, sizeof path, "/proc/%d/stat", (int)pid);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    char *p = strrchr(buf, ')');
    int ppid = -1;
    if (p) sscanf(p + 1, " %*c %d", &ppid);
    return ppid;
}

static int owned_by(pid_t pid, uid_t uid)
{
    char path[64];
    struct stat st;
    snprintf(path, sizeof path, "/proc/%d", (int)pid);
    return stat(path, &st) == 0 && st.st_uid == uid;
}

/* proportional set size in kB: what the process really costs in RAM */
static long pss_kb(pid_t pid)
{
    char path[64], line[128];
    long v = 0;
    snprintf(path, sizeof path, "/proc/%d/smaps_rollup", (int)pid);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, "Pss: %ld", &v) == 1) break;
    fclose(f);
    return v;
}

static void advise(int pidfd, struct iovec *iov, int n)
{
    if (n == 0) return;
    if (syscall(SYS_process_madvise, pidfd, iov, (size_t)n, MADV_PAGEOUT, 0) >= 0)
        return;
    /* one odd mapping rejects the whole batch: go one by one */
    for (int i = 0; i < n; i++)
        (void)!syscall(SYS_process_madvise, pidfd, &iov[i], (size_t)1, MADV_PAGEOUT, 0);
}

static void page_out(pid_t pid, uid_t uid)
{
    int pidfd = (int)syscall(SYS_pidfd_open, pid, 0);
    if (pidfd < 0) return;
    /* check again now that the pidfd pins the process (pid reuse) */
    if (!owned_by(pid, uid)) { close(pidfd); return; }
    char path[64], line[4352];
    snprintf(path, sizeof path, "/proc/%d/maps", (int)pid);
    FILE *f = fopen(path, "r");
    if (f) {
        struct iovec iov[BATCH];
        int n = 0;
        while (fgets(line, sizeof line, f)) {
            unsigned long a, b;
            if (sscanf(line, "%lx-%lx", &a, &b) != 2 || strstr(line, "[v"))
                continue;
            iov[n].iov_base = (void *)a;
            iov[n].iov_len = b - a;
            if (++n == BATCH) { advise(pidfd, iov, n); n = 0; }
        }
        advise(pidfd, iov, n);
        fclose(f);
    }
    close(pidfd);
}

int main(int argc, char **argv)
{
    if (argc != 2 || atoi(argv[1]) <= 1) {
        fprintf(stderr, "usage: caspian-compress PID\n");
        return 2;
    }
    pid_t root = atoi(argv[1]);
    uid_t uid = getuid();
    if (uid == 0 && getenv("DOAS_USER")) {
        struct passwd *pw = getpwnam(getenv("DOAS_USER"));
        if (!pw) return 1;
        uid = pw->pw_uid;
    }
    if (!owned_by(root, uid)) {
        fprintf(stderr, "caspian-compress: process %d is not yours\n", (int)root);
        return 1;
    }

    pid_t list[MAX_PROCS] = { root };
    int count = 1;
    for (int i = 0; i < count; i++) {
        DIR *d = opendir("/proc");
        if (!d) break;
        struct dirent *e;
        while ((e = readdir(d)) && count < MAX_PROCS) {
            pid_t p = atoi(e->d_name);
            if (p > 1 && p != getpid() && parent_of(p) == list[i] && owned_by(p, uid))
                list[count++] = p;
        }
        closedir(d);
    }

    long before = 0, after = 0;
    for (int i = 0; i < count; i++) before += pss_kb(list[i]);
    if (before < 40 * 1024)
        return 0;               /* too small to be worth the wake-up delay */
    for (int i = 0; i < count; i++) page_out(list[i], uid);
    for (int i = 0; i < count; i++) after += pss_kb(list[i]);
    printf("caspian-compress: pid %d (%d processes): %ld MB -> %ld MB in RAM\n",
           (int)root, count, before / 1024, after / 1024);
    return 0;
}
