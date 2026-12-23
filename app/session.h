#pragma once
#include "model.h"
#include <cerrno>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
struct Config {
  int frames = 3, entries = 4, lru = 0, assoc = 0, best = 0;
};
struct Session {
  string dir;
  const char *names[3] = {"/tmp/memviz_h2p", "/tmp/memviz_p2t",
                          "/tmp/memviz_t2h"};
  int out[3] = {-1, -1, -1}, cmd = -1, lockfd = -1, owned = 0, seq = 0;
  pid_t workers[3] = {};
  vector<pid_t> group;
  int stressfd = -1, turn = 0;
  Snapshot state[3]{};
  explicit Session(string d) : dir(d) { signal(SIGPIPE, SIG_IGN); }
  Session(const Session &) = delete;
  ~Session() { stop(); }
  static void reap(pid_t p) {
    if (p <= 0)
      return;
    for (int k = 0; k < 50; k++) {
      int r = waitpid(p, nullptr, WNOHANG);
      if (r == p || (r < 0 && errno == ECHILD))
        return;
      usleep(2000);
    }
    kill(p, SIGKILL);
    while (waitpid(p, nullptr, 0) < 0 && errno == EINTR) {
    }
  }
  void pause(bool yes) {
    if (!group.empty())
      killpg(group.front(), yes ? SIGSTOP : SIGCONT);
  }
  void endStress() {
    if (group.empty())
      return;
    pause(false);
    killpg(group.front(), SIGTERM);
    for (auto p : group)
      reap(p);
    group.clear();
    close(stressfd);
    stressfd = -1;
    turn = 0;
  }
  void stop() {
    endStress();
    for (auto p : workers)
      if (p > 0)
        kill(p, SIGINT);
    for (auto &p : workers) {
      reap(p);
      p = 0;
    }
    for (int &fd : out) {
      if (fd >= 0)
        close(fd);
      fd = -1;
    }
    if (cmd >= 0)
      close(cmd);
    cmd = -1;
    while (owned)
      unlink(names[--owned]);
    if (lockfd >= 0)
      close(lockfd);
    lockfd = -1;
  }
  static bool ready(int fd) {
    pollfd p{fd, POLLIN, 0};
    return poll(&p, 1, 2500) > 0;
  }
  static int copyfd(int fd) { return fcntl(fd, F_DUPFD_CLOEXEC, 10); }
  static void plug(int src, int dst) {
    if (dup2(src, dst) < 0)
      _exit(125);
  }
  bool start(Config c = {}) {
    stop();
    seq = 0;
    for (auto &s : state)
      s = Snapshot{};
    lockfd = open("/tmp/memviz-g8.lock",
                  O_CREAT | O_CLOEXEC | O_NOFOLLOW | O_RDWR, 0600);
    if (lockfd < 0 || flock(lockfd, LOCK_EX | LOCK_NB) < 0) {
      stop();
      return false;
    }
    // Pre-open both ends before exec. Only the intended endpoints survive exec.
    vector<int> transient;
    auto fail = [&]() {
      for (int x : transient)
        close(x);
      stop();
      return false;
    };
    auto keep = [&](int f) {
      if (f < 0)
        return -1;
      int x = copyfd(f);
      close(f);
      transient.push_back(x);
      return x;
    };
    int in[3], to[3], p[2];
    for (int i = 0; i < 3; i++) {
      unlink(names[i]);
      if (mkfifo(names[i], 0600))
        return fail();
      owned++;
      in[i] = keep(open(names[i], O_RDONLY | O_NONBLOCK | O_NOFOLLOW));
      to[i] = keep(open(names[i], O_WRONLY | O_NONBLOCK | O_NOFOLLOW));
      if (in[i] < 0 || to[i] < 0)
        return fail();
      fcntl(in[i], F_SETFL, 0);
      fcntl(to[i], F_SETFL, 0);
    }
    if (pipe2(p, O_CLOEXEC))
      return fail();
    int reader = keep(p[0]);
    cmd = p[1];
    const char *files[] = {"pager_worker", "tlb_worker", "heap_worker"};
    for (int i = 0; i < 3; i++) {
      if (pipe2(p, O_CLOEXEC))
        return fail();
      out[i] = p[0];
      int w = keep(p[1]);
      string path = dir + "/" + files[i], role = to_string(i),
             n = to_string(i == 0 ? c.frames : c.entries),
             mode = to_string(i == 0   ? c.lru
                              : i == 1 ? c.assoc
                                       : c.best);
      workers[i] = fork();
      if (workers[i] < 0)
        return fail();
      if (!workers[i]) {
        plug(i == 2 ? reader : in[i], 0);
        plug(w, 1);
        plug(to[(i + 1) % 3], 3);
        if (i == 2)
          plug(in[2], 4);
        execl(path.c_str(), path.c_str(), role.c_str(), n.c_str(), mode.c_str(),
              (char *)nullptr);
        _exit(127);
      }
    }
    for (int fd : transient)
      close(fd);
    for (int fd : out) {
      Snapshot r;
      if (!ready(fd) || read(fd, &r, sizeof r) != sizeof r || r.seq != -1) {
        stop();
        return false;
      }
    }
    return true;
  }
  bool stress(int n) {
    endStress();
    int p[2];
    if (n < 1 || n > 8 || pipe2(p, O_CLOEXEC))
      return false;
    stressfd = p[0];
    for (int i = 0; i < n; i++) {
      string path = dir + "/stress_proc", index = to_string(i);
      pid_t pg = i ? group.front() : 0;
      pid_t child = fork();
      if (child < 0) {
        close(p[1]);
        if (!i) {
          close(stressfd);
          stressfd = -1;
        }
        endStress();
        return false;
      }
      if (!child) {
        if (setpgid(0, pg) < 0)
          _exit(124);
        plug(p[1], 1);
        execl(path.c_str(), path.c_str(), index.c_str(), (char *)nullptr);
        _exit(127);
      }
      setpgid(child, pg);
      group.push_back(child);
      char mark;
      if (!ready(stressfd) || read(stressfd, &mark, 1) != 1 || mark != 'R') {
        close(p[1]);
        endStress();
        return false;
      }
    }
    close(p[1]);
    return true;
  }
  bool nextStress(Request &r) {
    return !group.empty() && !kill(group[turn++ % group.size()], SIGUSR1) &&
           ready(stressfd) && read(stressfd, &r, sizeof r) == sizeof r;
  }
  bool submit(Request r) {
    if (cmd < 0)
      return false;
    if (r.op == Flush)
      return kill(workers[1], SIGUSR1) == 0;
    if (r.op == Compact)
      return kill(workers[2], SIGUSR2) == 0;
    r.seq = ++seq;
    return write(cmd, &r, sizeof r) == sizeof r;
  }
  bool take(int i) {
    return read(out[i], &state[i], sizeof(Snapshot)) == sizeof(Snapshot);
  }
  bool execute(Request r) {
    if (!submit(r))
      return false;
    auto get = [&](int i) { return ready(out[i]) && take(i); };
    if (r.op == Flush)
      return get(1);
    if (!get(2))
      return false;
    if (!state[2].cycles)
      return true;
    return get(0) && get(1);
  }
};
