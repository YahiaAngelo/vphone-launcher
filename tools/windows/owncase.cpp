// owncase FOLDER...: makes empty folders that keep upper and lower case apart, and so does all that is made in them (NTFS; Windows allows it where WSL is installed)
#define WIN32_LEAN_AND_MEAN
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
int main(int c, char **v) { int bad = 0; for (int i = 1; i < c; i++) { CreateDirectoryA(v[i], nullptr); const HANDLE h = CreateFileA(v[i], FILE_WRITE_ATTRIBUTES, 7, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr); ULONG on = 1; if (h == INVALID_HANDLE_VALUE || !SetFileInformationByHandle(h, (FILE_INFO_BY_HANDLE_CLASS)23, &on, sizeof on)) { fprintf(stderr, "%s: Windows error %lu\n", v[i], GetLastError()); bad = 1; } if (h != INVALID_HANDLE_VALUE) CloseHandle(h); } return bad; }
