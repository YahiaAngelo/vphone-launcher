// The C compiler of `ios run PROJECT` (project.py, toolset.json): corrects one file that Swift's package manager writes wrongly on Windows, then starts Swift's own clang, which
// IOSRUN_CLANG names, with the same words. For a package of Objective-C with resources it writes a source with the folder of the build in it as it is, C:\Users\..., where C
// needs two of each \. It writes it anew for every build, so this has to happen just before the file is compiled.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

static void correct(const wchar_t *path) {
    FILE *f = _wfopen(path, L"rb"); if (!f) return; static char in[1 << 16], out[1 << 17]; size_t n = fread(in, 1, sizeof in - 1, f), k = 0; fclose(f); in[n] = 0;
    char *a = strstr(in, "bundleWithPath:@\""), *e; if (!a || n == sizeof in - 1) return; a += 17; e = strchr(a, '"'); if (!e || strstr(a, "\\\\") && strstr(a, "\\\\") < e || !memchr(a, '\\', e - a)) return;   // done already
    for (char *c = in; c < in + n; c++) { if (c >= a && c < e && *c == '\\') out[k++] = '\\'; out[k++] = *c; }
    if ((f = _wfopen(path, L"wb"))) { fwrite(out, 1, k, f); fclose(f); }
}

int wmain(int argc, wchar_t **argv) {
    static wchar_t clang[4096]; if (!GetEnvironmentVariableW(L"IOSRUN_CLANG", clang, 4096)) { fprintf(stderr, "cc: IOSRUN_CLANG is not set\n"); return 1; }
    for (int i = 1; i < argc; i++) { size_t n = wcslen(argv[i]); if (n > 26 && !wcscmp(argv[i] + n - 26, L"resource_bundle_accessor.m")) correct(argv[i]); }
    const wchar_t *c = GetCommandLineW(); if (*c == '"') { c++; while (*c && *c != '"') c++; if (*c) c++; } else while (*c && *c != ' ' && *c != '\t') c++;      // the words after the program's name, as they are
    size_t n = wcslen(c) + wcslen(clang) + 4; wchar_t *line = malloc(n * sizeof *line); swprintf(line, n, L"\"%ls\"%ls", clang, c);
    HANDLE j = CreateJobObjectW(0, 0); JOBOBJECT_EXTENDED_LIMIT_INFORMATION l = {0}; l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(j, JobObjectExtendedLimitInformation, &l, sizeof l);   // it ends when this ends
    STARTUPINFOW s = {sizeof s}; s.dwFlags = STARTF_USESTDHANDLES; s.hStdInput = GetStdHandle(STD_INPUT_HANDLE); s.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE); s.hStdError = GetStdHandle(STD_ERROR_HANDLE); PROCESS_INFORMATION p;
    if (!CreateProcessW(clang, line, 0, 0, TRUE, CREATE_SUSPENDED, 0, 0, &s, &p)) { fprintf(stderr, "cc: %ls does not start (Windows error %lu)\n", clang, GetLastError()); return 1; }
    AssignProcessToJobObject(j, p.hProcess); ResumeThread(p.hThread); WaitForSingleObject(p.hProcess, INFINITE); DWORD r = 1; GetExitCodeProcess(p.hProcess, &r); return (int)r;
}
