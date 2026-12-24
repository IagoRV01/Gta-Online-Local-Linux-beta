#include "engine/shot.h"
#include <windows.h>
#include <d3d11.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include "common/log.h"
#include "engine/gta.h"

namespace shot {
namespace {
typedef void (*PresentCallback)(void *swapChain);
void (*g_register)(PresentCallback) = nullptr;
void (*g_unregister)(PresentCallback) = nullptr;
std::atomic<int> g_state{0};   // 0 nothing, 1 wanted, 2 taken, 3 failed
std::string g_path;
float g_r[4];
std::vector<uint8_t> g_rgb;
int g_w = 0, g_h = 0;
const char *g_why = "";
const GUID kTexture2D = {0x6f15aaf2, 0xd208, 0x4e89, {0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c}};

bool Copy(IDXGISwapChain *sc) {   // on the game's render thread, right before the frame is shown
    ID3D11Texture2D *back = nullptr, *mine = nullptr, *flat = nullptr;
    ID3D11Device *dev = nullptr;
    ID3D11DeviceContext *ctx = nullptr;
    bool ok = false;
    if (FAILED(sc->GetBuffer(0, kTexture2D, reinterpret_cast<void **>(&back)))) { g_why = "no back buffer"; return false; }
    D3D11_TEXTURE2D_DESC d{};
    back->GetDesc(&d);
    back->GetDevice(&dev);
    dev->GetImmediateContext(&ctx);
    const bool bgra = d.Format == DXGI_FORMAT_B8G8R8A8_UNORM || d.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB;
    const bool rgba = d.Format == DXGI_FORMAT_R8G8B8A8_UNORM || d.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    if (!bgra && !rgba) g_why = "another pixel format";
    else {
        ID3D11Texture2D *src = back;
        D3D11_TEXTURE2D_DESC s = d;
        s.BindFlags = 0; s.MiscFlags = 0; s.SampleDesc = {1, 0}; s.ArraySize = 1; s.MipLevels = 1;
        if (d.SampleDesc.Count > 1) {
            s.Usage = D3D11_USAGE_DEFAULT; s.CPUAccessFlags = 0;
            if (SUCCEEDED(dev->CreateTexture2D(&s, nullptr, &flat))) { ctx->ResolveSubresource(flat, 0, back, 0, d.Format); src = flat; }
        }
        s.Usage = D3D11_USAGE_STAGING; s.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        D3D11_MAPPED_SUBRESOURCE m{};
        if ((d.SampleDesc.Count == 1 || flat) && SUCCEEDED(dev->CreateTexture2D(&s, nullptr, &mine))) {
            ctx->CopyResource(mine, src);
            if (SUCCEEDED(ctx->Map(mine, 0, D3D11_MAP_READ, 0, &m))) {
                const int x0 = (int)(g_r[0] * d.Width), y0 = (int)(g_r[1] * d.Height), w = (int)(g_r[2] * d.Width) - x0, h = (int)(g_r[3] * d.Height) - y0;
                g_h = h < 640 ? h : 640;
                g_w = (int)((long long)w * g_h / (h > 0 ? h : 1));
                g_rgb.assign((size_t)(g_w > 0 && g_h > 0 ? g_w * g_h * 3 : 0), 0);
                for (int y = 0; y < g_h; ++y) for (int x = 0; x < g_w; ++x) {   // each small pixel is the mean of the ones it covers
                    int sx = x0 + x * w / g_w, ex = x0 + (x + 1) * w / g_w, sy = y0 + y * h / g_h, ey = y0 + (y + 1) * h / g_h, c[3] = {0, 0, 0}, n = 0;
                    if (ex <= sx) ex = sx + 1;
                    if (ey <= sy) ey = sy + 1;
                    for (int j = sy; j < ey; ++j) { const uint8_t *p = static_cast<const uint8_t *>(m.pData) + (size_t)j * m.RowPitch + sx * 4; for (int i = sx; i < ex; ++i, p += 4, ++n) { c[0] += p[bgra ? 0 : 2]; c[1] += p[1]; c[2] += p[bgra ? 2 : 0]; } }
                    uint8_t *o = &g_rgb[(size_t)(y * g_w + x) * 3];   // blue first, as a BMP wants it
                    for (int k = 0; k < 3; ++k) o[k] = (uint8_t)(c[k] / n);
                }
                ctx->Unmap(mine, 0);
                ok = !g_rgb.empty();
            } else g_why = "the frame cannot be read";
        } else g_why = "no copy of the frame";
    }
    for (IUnknown *u : {(IUnknown *)flat, (IUnknown *)mine, (IUnknown *)ctx, (IUnknown *)dev, (IUnknown *)back}) if (u) u->Release();
    return ok;
}
void OnPresent(void *sc) { if (g_state.load() == 1) g_state = sc && Copy(static_cast<IDXGISwapChain *>(sc)) ? 2 : 3; }
}  // namespace

void Take(const std::string &bmpPath, float x0, float y0, float x1, float y1) {
    if (!g_register) {
        HMODULE h = GetModuleHandleA("ScriptHookV.dll");
        g_register = reinterpret_cast<decltype(g_register)>(reinterpret_cast<void *>(GetProcAddress(h, "?presentCallbackRegister@@YAXP6AXPEAX@Z@Z")));
        g_unregister = reinterpret_cast<decltype(g_unregister)>(reinterpret_cast<void *>(GetProcAddress(h, "?presentCallbackUnregister@@YAXP6AXPEAX@Z@Z")));
        if (!g_register || !g_unregister) { g_register = nullptr; return; }
    }
    g_path = bmpPath;
    g_r[0] = x0; g_r[1] = y0; g_r[2] = x1; g_r[3] = y1;
    g_state = 1;
    g_register(OnPresent);
}
bool Finish(int timeoutMs) {
    if (!g_register || !g_state.load()) return false;
    unsigned long long end = GetTickCount64() + (unsigned)timeoutMs;
    while (g_state.load() == 1 && GetTickCount64() < end) gta::Wait(0);
    int st = g_state.exchange(0);
    g_unregister(OnPresent);
    if (st != 2) { LOGW("shot", "-", "no picture: %s", st == 3 ? g_why : "no frame came"); return false; }
    std::string tmp = g_path + ".new";
    FILE *f = std::fopen(tmp.c_str(), "wb");
    if (!f) return false;
    const int row = (g_w * 3 + 3) & ~3, size = row * g_h;
    uint8_t hd[54] = {'B', 'M'};
    auto put = [&](int at, uint32_t v) { for (int i = 0; i < 4; ++i) hd[at + i] = (uint8_t)(v >> (8 * i)); };
    put(2, 54 + size); put(10, 54); put(14, 40); put(18, g_w); put(22, g_h); put(34, size);
    hd[26] = 1; hd[28] = 24;
    std::fwrite(hd, 1, 54, f);
    std::vector<uint8_t> line((size_t)row, 0);
    for (int y = g_h - 1; y >= 0; --y) { std::memcpy(line.data(), &g_rgb[(size_t)(y * g_w) * 3], (size_t)g_w * 3); std::fwrite(line.data(), 1, (size_t)row, f); }
    bool ok = std::fclose(f) == 0 && MoveFileExA(tmp.c_str(), g_path.c_str(), MOVEFILE_REPLACE_EXISTING);
    g_rgb.clear(); g_rgb.shrink_to_fit();
    if (ok) LOGI("shot", "-", "%dx%d: %s", g_w, g_h, g_path.c_str());
    return ok;
}
}  // namespace shot
