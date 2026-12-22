// ---------------------------------------------------------------- Crash recorder (off unless GoriOnline.trace exists next to the .asi)
// The game's own dumps hold only stacks. On the first access violation inside D3D11.DLL or GTA5.exe this one writes
// GoriCrash.bin: registers, the stack, and what every pointer in it leads to (three steps deep), so the model, shader and
// texture being drawn can be read afterwards (IslandBuilder/scripts/crashbin.py). It changes nothing and passes the exception on.
static LONG g_traceDone = 0;
static bool TraceReadable(uint64_t a, size_t n, size_t *got) {
    if (a < 0x10000 || a >= 0x7FFFFFFF0000ull) return false;
    MEMORY_BASIC_INFORMATION m; if (!VirtualQuery((void *)a, &m, sizeof m) || m.State != MEM_COMMIT || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) || !m.Protect) return false;
    size_t left = (size_t)((uint64_t)m.BaseAddress + m.RegionSize - a); *got = std::min(n, left); return *got >= 8;
}
static LONG CALLBACK TraceHandler(EXCEPTION_POINTERS *e) {
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    HMODULE m = nullptr; if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)e->ExceptionRecord->ExceptionAddress, &m)) return EXCEPTION_CONTINUE_SEARCH;
    if (m != GetModuleHandleA("d3d11.dll")) return EXCEPTION_CONTINUE_SEARCH;
    if (InterlockedExchange(&g_traceDone, 1)) return EXCEPTION_CONTINUE_SEARCH;
    FILE *f = fopen((g_dir + "GoriCrash.bin").c_str(), "wb"); if (!f) return EXCEPTION_CONTINUE_SEARCH;
    const CONTEXT &c = *e->ContextRecord; uint64_t head[20] = {(uint64_t)GetModuleHandleA(nullptr), (uint64_t)m, c.Rip, c.Rax, c.Rcx, c.Rdx, c.Rbx, c.Rsp, c.Rbp, c.Rsi, c.Rdi, c.R8, c.R9, c.R10, c.R11, c.R12, c.R13, c.R14, c.R15, 0};
    fwrite(head, 8, 20, f);
    std::set<uint64_t> seen; std::vector<uint64_t> now, next; size_t total = 0;
    auto rec = [&](uint64_t a, size_t n, bool follow) {
        size_t got; if (!TraceReadable(a, n, &got)) return; uint64_t h[2] = {a, got}; fwrite(h, 8, 2, f); fwrite((void *)a, 1, got, f); total += got;
        if (follow) for (size_t i = 0; i + 8 <= got; i += 8) { uint64_t p; memcpy(&p, (char *)a + i, 8); next.push_back(p); }
    };
    rec(c.Rsp, 0x2000, true); for (int i = 3; i < 19; ++i) next.push_back(head[i]);
    rec(c.R12 & ~0xFFFull, 0x2000, true);
    static const size_t SIZE[3] = {0x200, 0x140, 0x60};
    for (int d = 0; d < 3 && total < (48u << 20); ++d) {
        now.swap(next); next.clear();
        for (uint64_t p : now) { if ((p & 7) && d < 2) continue; if (!seen.insert(p).second) continue; rec(p, SIZE[d], d < 2); if (total > (48u << 20)) break; }
    }
    fclose(f); return EXCEPTION_CONTINUE_SEARCH;
}
static void TraceInit() { if (GetFileAttributesA((g_dir + "GoriOnline.trace").c_str()) != INVALID_FILE_ATTRIBUTES) AddVectoredExceptionHandler(1, TraceHandler); }
