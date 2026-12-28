// nettest: the phone's network as src/windows/posix/inet.cpp makes it (needs the internet): a name from 10.0.2.3, a page over TCP, an address by DHCP, a neighbour by ARP, and the PC's own services out of reach.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>
static int g_n, g_bad; static void say(bool ok, const char *what, const char *s, int v) { g_n++; if (!ok) g_bad++; printf("%s %s: %s (%d)\n", ok ? "right" : "WRONG", what, s, v); }
static struct sockaddr_in at(const char *a, int p) { struct sockaddr_in s{}; s.sin_family = AF_INET; s.sin_port = htons(p); inet_pton(AF_INET, a, &s.sin_addr); return s; } static const char *text(const struct sockaddr_in &a) { static char t[32]; return inet_ntop(AF_INET, &a.sin_addr, t, 32); }
static int get(int s, unsigned char *b, int n, struct sockaddr_in &f) { struct pollfd p{s, POLLIN, 0}; poll(&p, 1, 5000); socklen_t z = sizeof f; return (int)recvfrom(s, b, n, MSG_DONTWAIT, (struct sockaddr *)&f, &z); }
int main() {
    static unsigned char b[4096]; struct sockaddr_in f{}, h = at("0.0.0.0", 80); int s = socket(AF_INET, SOCK_DGRAM, 0), r, on = 1; const struct sockaddr_in d = at("10.0.2.3", 53);
    unsigned char q[] = "\1\2\1\0\0\1\0\0\0\0\0\0\7example\3com\0\0\1\0\1"; const int n = sizeof q - 1; sendto(s, q, n, 0, (const struct sockaddr *)&d, sizeof d); r = get(s, b, sizeof b, f); for (int i = n; i + 12 <= r;) { while (i < r - 12 && b[i] && b[i] < 192) i += 1 + b[i]; if (!b[i]) i--; const int l = b[i + 10] << 8 | b[i + 11]; if (b[i + 3] == 1 && l == 4) { memcpy(&h.sin_addr, b + i + 12, 4); break; } i += 12 + l; } say(r > n && f.sin_addr.s_addr == d.sin_addr.s_addr && h.sin_addr.s_addr, "a name from 10.0.2.3", text(h), r);
    s = socket(AF_INET, SOCK_STREAM, 0); r = connect(s, (struct sockaddr *)&h, sizeof h); const char *g = "GET / HTTP/1.0\r\nHost: example.com\r\n\r\n"; if (!r) send(s, g, strlen(g), 0); std::string page; while (!r) { const int k = (int)recv(s, b, sizeof b, 0); if (k <= 0) break; page.append((char *)b, k); } socklen_t z = sizeof f; getsockname(s, (struct sockaddr *)&f, &z); say(page.rfind("HTTP/1.", 0) == 0, "a page", page.substr(0, 15).c_str(), (int)page.size()); say(f.sin_addr.s_addr == at("10.0.2.15", 0).sin_addr.s_addr, "our end", text(f), ntohs(f.sin_port));
    for (int p : {135, 445}) { for (const char *a : {"127.0.0.1", "10.0.2.2", "10.0.2.3", "10.0.2.15", "0.0.0.0"}) { const auto m = at(a, p); s = socket(AF_INET, SOCK_STREAM, 0); r = connect(s, (const struct sockaddr *)&m, sizeof m); say(r != 0, a, r ? strerror(errno) : "REACHED", p); close(s); } struct sockaddr_in6 m{}; m.sin6_family = AF_INET6; m.sin6_addr.s6_addr[15] = 1; m.sin6_port = htons(p); s = socket(AF_INET6, SOCK_STREAM, 0); r = connect(s, (struct sockaddr *)&m, sizeof m); say(r != 0, "::1", r ? strerror(errno) : "REACHED", p); close(s); }
    s = socket(AF_INET, SOCK_DGRAM, 0); auto m = at("0.0.0.0", 68); r = bind(s, (struct sockaddr *)&m, sizeof m); unsigned char o[300] = {1, 1, 6, 0, 9}; const unsigned char ask[] = {99, 130, 83, 99, 53, 1, 1, 255}; memcpy(o + 236, ask, sizeof ask); m = at("255.255.255.255", 67); setsockopt(s, SOL_SOCKET, SO_BROADCAST, &on, 4); sendto(s, o, sizeof o, 0, (struct sockaddr *)&m, sizeof m); r = get(s, b, sizeof b, f); m = at("0.0.0.0", 0); memcpy(&m.sin_addr, b + 16, 4); say(r >= 300 && !strcmp(text(m), "10.0.2.15"), "DHCP", text(m), r);
    s = socket(AF_PACKET, SOCK_RAW, 0); unsigned char a[42] = {255, 255, 255, 255, 255, 255, 0x52, 0x54, 0, 0x12, 0x34, 0x56, 8, 6, 0, 1, 8, 0, 6, 4, 0, 1, 0x52, 0x54, 0, 0x12, 0x34, 0x56, 10, 0, 2, 15, 0, 0, 0, 0, 0, 0, 10, 0, 2, 2}; send(s, a, sizeof a, 0); r = get(s, b, sizeof b, f); say(r >= 42 && b[21] == 2 && !memcmp(b + 28, a + 38, 4), "ARP", "10.0.2.2", r);
    printf("%d of %d right\n", g_n - g_bad, g_n); return !!g_bad; }
