// For ostest and memtest on Windows, which take the platform layer without the engine's process table: a program's number is Windows' own there.
#include <cstdint>
uint32_t posix_win(int pid) { return (uint32_t)pid; }
