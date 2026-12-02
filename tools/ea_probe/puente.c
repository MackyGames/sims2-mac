// puente <bloque.bin> <ayudante.exe> <carpeta> : hands an inherited section to the helper. Reports only which
// offsets changed and the exit code, never the values (they could carry licence or account data).
#include <windows.h>
#include <stdio.h>
int main(int n, char** v) {
    if (n < 4) return 2;
    setvbuf(stdout, 0, _IONBF, 0);
    static unsigned char was[4096];
    FILE* f = fopen(v[1], "rb"); if (!f || fread(was, 1, 4096, f) != 4096) { puts("sin bloque"); return 2; } fclose(f);
    SECURITY_ATTRIBUTES sa = { sizeof sa, 0, TRUE };
    HANDLE s = CreateFileMappingA(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, 4096, 0);
    unsigned char* p = MapViewOfFile(s, FILE_MAP_ALL_ACCESS, 0, 0, 4096);
    if (!p) return 3;
    memcpy(p, was, 4096);
    char line[1024]; snprintf(line, sizeof line, "\"%s\" /SMOID=%u", v[2], (unsigned)(UINT_PTR)s);
    STARTUPINFOA si = { sizeof si }; PROCESS_INFORMATION pi;
    if (!CreateProcessA(0, line, 0, 0, TRUE, 0, 0, v[3], &si, &pi)) { printf("CreateProcess error %lu\n", GetLastError()); return 4; }
    printf("ayudante abierto, seccion %u\n", (unsigned)(UINT_PTR)s);
    DWORD t0 = GetTickCount(), code = 0, w;
    do {
        w = WaitForSingleObject(pi.hProcess, 500);
        for (int i = 0; i < 4096;) {
            if (p[i] == was[i]) { i++; continue; }
            int a = i; while (i < 4096 && p[i] != was[i]) i++;
            printf("%lu ms: cambio en 0x%x, %d bytes\n", GetTickCount() - t0, a, i - a);
        }
        memcpy(was, p, 4096);
    } while (w == WAIT_TIMEOUT && GetTickCount() - t0 < 300000);
    if (w == WAIT_TIMEOUT) puts("sigue abierto tras 5 min (no se cierra)");
    else { GetExitCodeProcess(pi.hProcess, &code); printf("salida 0x%lx tras %lu ms\n", code, GetTickCount() - t0); }
    return 0;
}
