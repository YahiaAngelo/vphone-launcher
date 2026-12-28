// ports [REGION]: every port of a running boot that holds undelivered messages, who receives it and how it is watched; then, for each
// program named after it, who holds the reply rights of the ports it waits on. Reads only (a private copy of the mapping).
#include "../../src/ipc.h"
#include <fcntl.h>
#include <filesystem>
#include <sys/mman.h>
int main(int c, char **v) {
    std::string f = c > 1 && v[1][0] == '/' ? v[1] : ""; if (f.empty()) { auto t = std::filesystem::file_time_type::min(); for (auto &d : std::filesystem::directory_iterator("/dev/shm")) if (d.path().filename().string().rfind("iosrun-", 0) == 0 && std::filesystem::last_write_time(d) >= t) { t = std::filesystem::last_write_time(d); f = d.path(); } }
    int fd = open(f.c_str(), O_RDONLY); if (mmap((void *)kShared, kSharedSize, PROT_READ, MAP_SHARED | MAP_FIXED_NOREPLACE | MAP_NORESERVE, fd, 0) == MAP_FAILED) { perror(f.c_str()); return 1; }
    auto who = [](Space *s) { return s ? std::string(s->name) + "/" + std::to_string(s->pid) : std::string("nobody"); };
    for (auto &[pid, s] : *SH->spaces) { if (s->dead) continue; for (auto &[n, e] : s->names) if (e.type & T_RECV && e.p->qn) { Port *p = e.p; printf("%s port %#x: %u waiting, first %#x from pid %u, %u bytes; watched %d, receivers %u, in %zu sets", who(s).c_str(), n, p->qn, p->head ? p->head->id : 0, p->head ? p->head->pid : 0, p->head ? p->head->size : 0, p->watched, p->waiters, p->sets.size()); for (Port *q : p->sets) printf(" (set %#x watched %d receivers %u)", q->rname, q->watched, q->waiters); printf("; events pending %zu\n", s->events.size()); } }
    for (int i = 1; i < c; i++) if (v[i][0] != '/') for (auto &[pid, s] : *SH->spaces) if (std::string(s->name) == v[i] && !s->dead) for (auto &[n, e] : s->names) if (e.type & T_RECV && e.p->waiters) { Port *p = e.p; printf("%s waits on %#x: send rights %u, one-time rights %u, queued %u\n", who(s).c_str(), n, p->srights, p->sorights, p->qn); for (auto &[q, o] : *SH->spaces) for (auto &[m, x] : o->names) if (x.p == p && !(x.type & T_RECV)) printf("    %s holds %s as %#x\n", who(o).c_str(), x.type & T_SONCE ? "one-time" : "send", m);
        for (auto &[q, o] : *SH->spaces) for (auto &[m, x] : o->names) if (x.type & T_RECV) for (Msg *g = x.p->head; g; g = g->next) if (g->reply == p) printf("    a message %#x still queued at %s port %#x carries it\n", g->id, who(o).c_str(), m); }
}
