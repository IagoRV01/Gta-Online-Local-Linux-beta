// The computers in the rooms: a real web browser (Chromium) inside the game. GoriBrowser/GoriBrowser.exe, next to the game, draws the
// pages off-screen into shared memory (IslandBuilder/GoriBrowser); here the picture goes onto the monitor's glass, over the finished
// frame (ScriptHookV's present callback, Direct3D 11), and mouse, keyboard and controller go back to it.
#include <d3d11.h>
struct BrEvent { unsigned kind; int a, b, c, d; };
struct BrShared {      // the same as in GoriBrowser/src/main.rs: change both
    unsigned magic, w, h; volatile unsigned frame, front, beat, ready, loading, cursor, off, head, tail, goto_seq, full, editable, pad; BrEvent events[256]; char goto_url[1024], title[256];
};
static const int BR_W = 1280, BR_H = 720, BR_HEAD = 8192;
static const size_t BR_TOTAL = BR_HEAD + 3u * BR_W * BR_H * 4;
struct BrVertex { float x, y, z, w, u, v; };
static struct {
    bool on = false, hooked = false, padMode = false, mouseDown = false; int screen = -1, openedAt = 0, closedAt = 0, offSeen = 0, clickAt = 0, clicks = 0; HANDLE map = nullptr, proc = nullptr; BrShared *shm = nullptr; float mx = BR_W / 2.f, my = BR_H / 2.f, lcx = -1, lcy = -1, wheel = 0;
    CRITICAL_SECTION cs; bool csInit = false; BrVertex quad[4]; volatile bool draw = false; volatile int curX = 0, curY = 0;
} g_br;
static bool ComputerOn() { return g_br.on; }
static void BrSend(unsigned kind, int a = 0, int b = 0, int c = 0, int d = 0) {
    if (!g_br.shm || !g_br.csInit) return; EnterCriticalSection(&g_br.cs); unsigned h = g_br.shm->head; if (h - g_br.shm->tail < 250) { g_br.shm->events[h % 256] = {kind, a, b, c, d}; MemoryBarrier(); g_br.shm->head = h + 1; } LeaveCriticalSection(&g_br.cs);
}
// ---------------------------------------------------------------- drawing (the game's render thread)
static struct { ID3D11Device *dev = nullptr; ID3D11DeviceContext *ctx = nullptr, *def = nullptr; ID3D11Texture2D *tex = nullptr; ID3D11ShaderResourceView *srv = nullptr; ID3D11VertexShader *vs = nullptr; ID3D11PixelShader *ps = nullptr; ID3D11InputLayout *il = nullptr; ID3D11Buffer *vb = nullptr; ID3D11SamplerState *smp = nullptr; ID3D11RasterizerState *rs = nullptr; ID3D11DepthStencilState *ds = nullptr; bool bad = false; } g_bd;
static const char BR_HLSL[] = "Texture2D t:register(t0);SamplerState s:register(s0);struct V{float4 p:SV_Position;float2 u:TEXCOORD0;};V vs(float4 p:POSITION,float2 u:TEXCOORD0){V o;o.p=p;o.u=u;return o;}float4 ps(V i):SV_Target{return float4(t.Sample(s,i.u).rgb,1);}";
static bool BrDevice(IDXGISwapChain *sc) {
    typedef HRESULT(WINAPI * CompileFn)(LPCVOID, SIZE_T, LPCSTR, const void *, void *, LPCSTR, LPCSTR, UINT, UINT, ID3D10Blob **, ID3D10Blob **); CompileFn comp = nullptr;
    if (FAILED(sc->GetDevice(__uuidof(ID3D11Device), (void **)&g_bd.dev))) return false; g_bd.dev->GetImmediateContext(&g_bd.ctx); if (FAILED(g_bd.dev->CreateDeferredContext(0, &g_bd.def))) return false;
    for (const char *d : {"d3dcompiler_47.dll", "d3dcompiler_46.dll", "d3dcompiler_43.dll"}) if (HMODULE m = LoadLibraryA(d)) if ((comp = (CompileFn)GetProcAddress(m, "D3DCompile"))) break; if (!comp) return false;
    ID3D10Blob *v = nullptr, *p = nullptr, *e = nullptr; if (FAILED(comp(BR_HLSL, sizeof BR_HLSL - 1, "br", nullptr, nullptr, "vs", "vs_4_0", 0, 0, &v, &e)) || FAILED(comp(BR_HLSL, sizeof BR_HLSL - 1, "br", nullptr, nullptr, "ps", "ps_4_0", 0, 0, &p, &e))) return false;
    D3D11_INPUT_ELEMENT_DESC il[] = {{"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0}, {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0}};
    bool ok = SUCCEEDED(g_bd.dev->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &g_bd.vs)) && SUCCEEDED(g_bd.dev->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &g_bd.ps)) && SUCCEEDED(g_bd.dev->CreateInputLayout(il, 2, v->GetBufferPointer(), v->GetBufferSize(), &g_bd.il)); v->Release(); p->Release(); if (!ok) return false;
    D3D11_TEXTURE2D_DESC td{}; td.Width = BR_W; td.Height = BR_H; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_B8G8R8A8_UNORM; td.SampleDesc.Count = 1; td.Usage = D3D11_USAGE_DYNAMIC; td.BindFlags = D3D11_BIND_SHADER_RESOURCE; td.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    D3D11_BUFFER_DESC bd{}; bd.ByteWidth = sizeof g_br.quad; bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_VERTEX_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE; D3D11_SAMPLER_DESC sd{}; sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sd.MaxLOD = 100;
    D3D11_RASTERIZER_DESC rd{}; rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE; D3D11_DEPTH_STENCIL_DESC dd{};
    return SUCCEEDED(g_bd.dev->CreateTexture2D(&td, nullptr, &g_bd.tex)) && SUCCEEDED(g_bd.dev->CreateShaderResourceView(g_bd.tex, nullptr, &g_bd.srv)) && SUCCEEDED(g_bd.dev->CreateBuffer(&bd, nullptr, &g_bd.vb)) && SUCCEEDED(g_bd.dev->CreateSamplerState(&sd, &g_bd.smp)) && SUCCEEDED(g_bd.dev->CreateRasterizerState(&rd, &g_bd.rs)) && SUCCEEDED(g_bd.dev->CreateDepthStencilState(&dd, &g_bd.ds));
}
static void BrCursor(uint8_t *px, int pitch, int cx, int cy, unsigned kind) {      // arrow, hand or text bar, painted into the picture
    static const char *ARROW[] = {"X", "XX", "X.X", "X..X", "X...X", "X....X", "X.....X", "X......X", "X.......X", "X........X", "X.....XXXX", "X..X..X", "X.X X..X", "XX  X..X", "X    X..X", "     X..X", "      XX"};
    static const char *HAND[] = {"    XX", "   X..X", "   X..X", "   X..X", "   X..XXX", "   X..X..XXX", "XX X..X..X..XX", "X..X..X..X..X.X", "X...........X.X", " X............X", "  X...........X", "  X..........X", "   X........X", "    X.......X", "    XXXXXXXXX"}; static const char *BAR[] = {"XXX XXX", "   X", "   X", "   X", "   X", "   X", "   X", "   X", "   X", "   X", "   X", "   X", "XXX XXX"};
    const char **s = ARROW; int n = 17, ox = 0, oy = 0; if (kind == 2) { s = HAND; n = 15; ox = 5; } else if (kind == 3) { s = BAR; n = 13; ox = 3; oy = 6; }
    for (int j = 0; j < n * 3 / 2; ++j) for (int i = 0; i < 24; ++i) { int r = j * 2 / 3, c = i * 2 / 3; if (c >= (int)std::strlen(s[r])) continue; char k = s[r][c]; int x = cx + i - ox * 3 / 2, y = cy + j - oy * 3 / 2; if (k == ' ' || x < 0 || y < 0 || x >= BR_W || y >= BR_H) continue; uint8_t v = k == 'X' ? (kind == 3 ? 90 : 0) : 255; uint8_t *q = px + y * pitch + x * 4; q[0] = q[1] = q[2] = v; }
}
static void BrPresent(void *chain) {
    if (!g_br.draw || g_bd.bad || !g_br.shm) return; auto *sc = (IDXGISwapChain *)chain; if (!g_bd.dev && !BrDevice(sc)) { g_bd.bad = true; return; }
    ID3D11Texture2D *bb = nullptr; if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void **)&bb))) return; D3D11_TEXTURE2D_DESC d; bb->GetDesc(&d); ID3D11RenderTargetView *rt = nullptr; g_bd.dev->CreateRenderTargetView(bb, nullptr, &rt); bb->Release(); if (!rt) return; D3D11_MAPPED_SUBRESOURCE m; ID3D11DeviceContext *c = g_bd.def;
    static unsigned was = ~0u; static int wx = -1, wy = -1; unsigned f = g_br.shm->frame; int x = g_br.curX, y = g_br.curY; if (f != was || x != wx || y != wy) if (SUCCEEDED(g_bd.ctx->Map(g_bd.tex, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        was = f; wx = x; wy = y; const uint8_t *s = (const uint8_t *)g_br.shm + BR_HEAD + (size_t)(g_br.shm->front % 3) * BR_W * BR_H * 4; for (int r = 0; r < BR_H; ++r) memcpy((uint8_t *)m.pData + r * m.RowPitch, s + r * BR_W * 4, BR_W * 4); BrCursor((uint8_t *)m.pData, m.RowPitch, x, y, g_br.shm->cursor); g_bd.ctx->Unmap(g_bd.tex, 0); }
    if (SUCCEEDED(c->Map(g_bd.vb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { EnterCriticalSection(&g_br.cs); memcpy(m.pData, g_br.quad, sizeof g_br.quad); LeaveCriticalSection(&g_br.cs); c->Unmap(g_bd.vb, 0); }
    D3D11_VIEWPORT vp{0, 0, (float)d.Width, (float)d.Height, 0, 1}; UINT st = sizeof(BrVertex), of = 0; c->RSSetViewports(1, &vp); c->OMSetRenderTargets(1, &rt, nullptr); c->OMSetBlendState(nullptr, nullptr, ~0u); c->OMSetDepthStencilState(g_bd.ds, 0); c->RSSetState(g_bd.rs); c->IASetInputLayout(g_bd.il); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP); c->IASetVertexBuffers(0, 1, &g_bd.vb, &st, &of);
    c->VSSetShader(g_bd.vs, nullptr, 0); c->PSSetShader(g_bd.ps, nullptr, 0); c->PSSetShaderResources(0, 1, &g_bd.srv); c->PSSetSamplers(0, 1, &g_bd.smp); c->Draw(4, 0); ID3D11CommandList *cl = nullptr; if (SUCCEEDED(c->FinishCommandList(FALSE, &cl))) { g_bd.ctx->ExecuteCommandList(cl, TRUE); cl->Release(); } rt->Release();      // TRUE: the game's own state comes back by itself
}
// ---------------------------------------------------------------- the browser's process: started when a computer is switched on, gone two minutes after
static bool BrStart() {
    if (g_br.proc) { if (WaitForSingleObject(g_br.proc, 0) == WAIT_TIMEOUT) return true; CloseHandle(g_br.proc); g_br.proc = nullptr; Log("computer: the browser had closed"); }
    std::string exe = g_dir + "GoriBrowser\\GoriBrowser.exe", name = "Local\\GoriBrowser_" + std::to_string(GetCurrentProcessId()); if (GetFileAttributesA(exe.c_str()) == INVALID_FILE_ATTRIBUTES) { Notify("This computer needs the ~b~GoriBrowser~s~ folder next to the game."); Log("computer: no %s", exe.c_str()); return false; }
    if (!g_br.csInit) { InitializeCriticalSection(&g_br.cs); g_br.csInit = true; } if (!g_br.shm) { g_br.map = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, (DWORD)BR_TOTAL, name.c_str()); g_br.shm = g_br.map ? (BrShared *)MapViewOfFile(g_br.map, FILE_MAP_ALL_ACCESS, 0, 0, BR_TOTAL) : nullptr; if (!g_br.shm) return false; }
    memset(g_br.shm, 0, sizeof *g_br.shm); g_br.shm->magic = 0x42524731; g_br.shm->w = BR_W; g_br.shm->h = BR_H;
    std::string cmd = "\"" + exe + "\" --gb-shm=" + name + " --gb-parent=" + std::to_string(GetCurrentProcessId()) + " \"--gb-data=" + g_dir + "GoriBrowser\\data\"", cwd = g_dir + "GoriBrowser"; std::vector<char> c(cmd.begin(), cmd.end()); c.push_back(0); STARTUPINFOA si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
    if (!CreateProcessA(exe.c_str(), c.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, cwd.c_str(), &si, &pi)) { Log("computer: could not start the browser (%lu)", GetLastError()); return false; } CloseHandle(pi.hThread); g_br.proc = pi.hProcess;
    if (!g_br.hooked) { auto reg = (void (*)(void (*)(void *)))GetProcAddress(GetModuleHandleA("ScriptHookV.dll"), "?presentCallbackRegister@@YAXP6AXPEAX@Z@Z"); if (reg) { reg(BrPresent); g_br.hooked = true; } else Log("computer: ScriptHookV has no present callback"); } Log("computer: browser started"); return g_br.hooked;
}
static void BrWarm() { if (BrStart() && !g_br.on) { BrSend(6, 0); g_br.closedAt = Now(); } }
static Vec3 BrCorner(const float *p) { return V3(p[0], p[1], p[2]); }
static bool ComputerOpen(int screen) {
    if (screen < 0 || screen >= ISL_CNT(GSCREENS) || !BrStart()) return false; const GScreen &s = GSCREENS[screen]; g_br.on = true; g_br.screen = screen; g_br.openedAt = Now(); g_br.offSeen = (int)g_br.shm->off; g_br.wheel = 0; g_br.mouseDown = false;
    Vec3 bl = BrCorner(s.bl), br = BrCorner(s.br), tl = BrCorner(s.tl), c = V3((br.x + tl.x) / 2, (br.y + tl.y) / 2, (br.z + tl.z) / 2); float ux = br.x - bl.x, uy = br.y - bl.y, uz = br.z - bl.z, vx = tl.x - bl.x, vy = tl.y - bl.y, vz = tl.z - bl.z, W = std::sqrt(ux * ux + uy * uy + uz * uz), H = std::sqrt(vx * vx + vy * vy + vz * vz);
    float nx = (uy * vz - uz * vy) / W / H, ny = (uz * vx - ux * vz) / W / H, nz = (ux * vy - uy * vx) / W / H, d = std::max(H, W * 9 / 16) * 1.08f / 2 / std::tan(20.f / 57.2958f); ActCam(V3(c.x + nx * d, c.y + ny * d, c.z + nz * d), c, 40.f); N(N_SET_CAM_NEAR_CLIP, g_actCam, 0.03f); BrSend(6, 1); g_br.padMode = !NB(N<int>(N_IS_USING_KEYBOARD_AND_MOUSE, 2)); BrSend(11, g_br.padMode); Sound("SELECT", "HUD_FRONTEND_DEFAULT_SOUNDSET"); return true;
}
static void ComputerClose() { if (!g_br.on) return; g_br.on = false; g_br.draw = false; g_br.closedAt = Now(); g_noPauseUntil = Now() + 700; BrSend(6, 0); ActCamEnd(); N(N_SET_ENTITY_VISIBLE, Me(), 1, 0); }
// the glass on the screen: its corners, with the perspective (each corner's weight from where the diagonals cross)
static bool BrQuad(float q[4][2]) {
    const GScreen &s = GSCREENS[g_br.screen]; const float *c[4] = {s.tl, s.tr, s.bl, s.br}; for (int i = 0; i < 4; ++i) if (!NB(N<int>(N_GET_SCREEN_COORD_FROM_WORLD_COORD, c[i][0], c[i][1], c[i][2], &q[i][0], &q[i][1]))) return false;
    float x1 = q[0][0], y1 = q[0][1], x2 = q[3][0], y2 = q[3][1], x3 = q[1][0], y3 = q[1][1], x4 = q[2][0], y4 = q[2][1], den = (x1 - x2) * (y3 - y4) - (y1 - y2) * (x3 - x4); if (std::fabs(den) < 1e-7f) return false; float t = ((x1 - x3) * (y3 - y4) - (y1 - y3) * (x3 - x4)) / den, u = ((x1 - x3) * (y1 - y2) - (y1 - y3) * (x1 - x2)) / den; if (t <= 0.01f || t >= 0.99f || u <= 0.01f || u >= 0.99f) return false;
    float w[4] = {1 / (1 - t), 1 / (1 - u), 1 / u, 1 / t}; EnterCriticalSection(&g_br.cs); for (int i = 0; i < 4; ++i) g_br.quad[i] = {(q[i][0] * 2 - 1) * w[i], (1 - q[i][1] * 2) * w[i], 0.f, w[i], (float)(i & 1), (float)(i >> 1)}; LeaveCriticalSection(&g_br.cs); return true;
}
static void ComputerTick() {
    // the room hardly moves behind the screen: 30 pictures a second are plenty and leave the processor to the browser
    if (g_br.on) { static LARGE_INTEGER last{}, fq{}; if (!fq.QuadPart) QueryPerformanceFrequency(&fq); LARGE_INTEGER t; QueryPerformanceCounter(&t); double left = 33.0 - (t.QuadPart - last.QuadPart) * 1000.0 / fq.QuadPart; if (left > 1 && left < 34) Sleep((DWORD)left); QueryPerformanceCounter(&last); }
    if (g_br.proc && !g_br.on && Now() - g_br.closedAt > 120000) { BrSend(9); CloseHandle(g_br.proc); g_br.proc = nullptr; Log("computer: browser switched off"); }
    if (!g_br.on) return; int now = Now(); for (int g : {0, 1, 2}) N(N_DISABLE_ALL_CONTROL_ACTIONS, g); g_noPauseUntil = now + 300; N(N_HIDE_HUD_AND_RADAR_THIS_FRAME); N(N_SET_ENTITY_LOCALLY_INVISIBLE, Me()); auto jp = [](int c) { return NB(N<int>(N_IS_DISABLED_CONTROL_JUST_PRESSED, 2, c)); }; auto dn = [](int c) { return NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 2, c)); };
    if (Dead(Me()) || (g_br.proc && WaitForSingleObject(g_br.proc, 0) == WAIT_OBJECT_0) || g_br.shm->ready == 99) { Log("computer: the browser is gone"); Notify("The computer crashed."); if (g_br.proc) { CloseHandle(g_br.proc); g_br.proc = nullptr; } ComputerClose(); return; } if ((int)g_br.shm->off != g_br.offSeen) { ComputerClose(); return; }
    float q[4][2]; bool still = now - g_br.openedAt > 650; g_br.draw = g_br.shm->ready == 1 && g_br.shm->frame && BrQuad(q); if (!g_br.shm->ready) { Text("Starting...", .5f, .48f, .5f, 0, 255, 255, 255, 255, 0); return; } if (!g_br.draw || !still) return;
    bool pad = !NB(N<int>(N_IS_USING_KEYBOARD_AND_MOUSE, 2)); if (pad != g_br.padMode) { g_br.padMode = pad; BrSend(11, pad); } float ox = g_br.mx, oy = g_br.my, dt = N<float>(N_GET_FRAME_TIME); bool down;
    if (pad) {
        auto ax = [](int c) { float v = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 2, c); return std::fabs(v) < .12f ? 0.f : v * std::fabs(v); }; g_br.mx += ax(195) * 950.f * dt; g_br.my += ax(196) * 950.f * dt; g_br.wheel -= ax(198) * 1500.f * dt; down = dn(201) || dn(208);
        if (jp(202)) { if (g_br.shm->full) { BrSend(4, 0, VK_ESCAPE); BrSend(4, 1, VK_ESCAPE); } else { ComputerClose(); return; } } if (jp(203)) { BrSend(4, 0, VK_BACK); BrSend(5, 0, 8); BrSend(4, 1, VK_BACK); } if (jp(204)) BrSend(10); if (jp(205)) BrSend(7, 1); if (jp(206)) BrSend(7, 2);
    } else {
        N(N_SET_MOUSE_CURSOR_THIS_FRAME); float cx = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 2, 239), cy = N<float>(N_GET_DISABLED_CONTROL_NORMAL, 2, 240); g_br.mx = (cx - q[0][0]) / (q[3][0] - q[0][0]) * BR_W; g_br.my = (cy - q[0][1]) / (q[3][1] - q[0][1]) * BR_H; down = dn(237) || NB(N<int>(N_IS_DISABLED_CONTROL_PRESSED, 0, 24));
        if (jp(241)) g_br.wheel += 120; if (jp(242)) g_br.wheel -= 120; if (jp(238)) { BrSend(2, 1, 1, 1); BrSend(2, 1, 0, 1); }
    }
    g_br.mx = std::clamp(g_br.mx, 0.f, BR_W - 1.f); g_br.my = std::clamp(g_br.my, 0.f, BR_H - 1.f); g_br.curX = (int)g_br.mx; g_br.curY = (int)g_br.my; if ((int)ox != g_br.curX || (int)oy != g_br.curY) BrSend(1, g_br.curX, g_br.curY, g_br.mouseDown ? 16 : 0);
    if (down != g_br.mouseDown) { g_br.mouseDown = down; if (down) { g_br.clicks = now - g_br.clickAt < 400 && std::hypot(g_br.mx - g_br.lcx, g_br.my - g_br.lcy) < 8 ? g_br.clicks % 3 + 1 : 1; g_br.clickAt = now; g_br.lcx = g_br.mx; g_br.lcy = g_br.my; } BrSend(2, 0, down, g_br.clicks, down ? 16 : 0); }
    if (std::fabs(g_br.wheel) >= 20) { int w = (int)g_br.wheel; g_br.wheel = 0; BrSend(3, 0, w); }
}
// from the game's window procedure: true = the computer keeps the key
static bool ComputerKey(DWORD key, BYTE scan, BOOL ext, BOOL alt, BOOL up) {
    if (!g_br.on) return false; if (!g_br.draw) return true; if (key == VK_ESCAPE && !g_br.shm->full) { if (!up) g_br.offSeen = -1; return true; }
    int mod = 0; bool sh = GetKeyState(VK_SHIFT) & 0x8000, ct = GetKeyState(VK_CONTROL) & 0x8000, al = alt || (GetKeyState(VK_MENU) & 0x8000); bool gr = ct && al; if (sh) mod |= 2; if (ct && !gr) mod |= 4; if (al && !gr) mod |= 8; BrSend(4, up ? 1 : 0, (int)key, 1 | scan << 16 | (ext ? 1 << 24 : 0) | (up ? 0xC0000000 : 0), mod); if (up) return true;
    if (mod & 12) return true; BYTE ks[256] = {0}; for (int v : {VK_SHIFT, VK_CONTROL, VK_MENU, VK_RMENU, VK_LCONTROL}) ks[v] = GetKeyState(v) & 0x80; ks[VK_CAPITAL] = GetKeyState(VK_CAPITAL) & 1; WCHAR w[8]; int n = ToUnicode(key, scan, ks, w, 8, 0); for (int i = 0; i < n; ++i) if (w[i] >= 32 || w[i] == 8 || w[i] == 13 || w[i] == 9) BrSend(5, 0, w[i]); return true;
}
// `pc <n>`: sit at the n-th nearest computer and switch it on; `pcgo <address>`
static void ComputerCommand(int n) { GaUse('P', n); if (g_ga.i >= 0 && GACTS[g_ga.i].scr >= 0) ComputerOpen(GACTS[g_ga.i].scr); }
static void ComputerGo(const std::string &u) { if (!g_br.shm) return; std::snprintf(g_br.shm->goto_url, sizeof g_br.shm->goto_url, "%s", u.c_str()); MemoryBarrier(); ++g_br.shm->goto_seq; }
static void ComputerInfo() { if (!g_br.shm) { Log("computer: off"); return; } Log("computer: on %d draw %d bad %d ready %u frame %u loading %u cursor %u full %u editable %u title %s", g_br.on, g_br.draw, g_bd.bad, g_br.shm->ready, g_br.shm->frame, g_br.shm->loading, g_br.shm->cursor, g_br.shm->full, g_br.shm->editable, g_br.shm->title); }
