/* rollback.343: the menu's pictures, from the player's own loadfile.afs
 * (ui_sprites.h).
 *
 * An XPR0 file: "XPR0", u32 total size, u32 header size, then resource
 * headers until 0xFFFFFFFF. A texture (common type 4) is 20 bytes: common,
 * data offset (from the header's end), lock, format, size; a palette (type 3)
 * is 12: common, data offset, lock. The sprite XPRs use two formats, both
 * swizzled with one level: P8 (0x0B; its palette is the next resource,
 * 256 x D3DCOLOR) and A8 (0x19, drawn white). */
#include "ui_sprites.h"

#include <d3d11.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <map>

#include "../game/doa2u_costumes.h"   /* doa3_loadfile_entry */
#include "../d3d/d3d8_swizzle.h"

extern "C" ID3D11Device *d3d8_GetD3D11Device(void);

namespace {

struct Entry {
    unsigned char *data = nullptr;
    size_t n = 0;
    bool tried = false;
};
struct Tex {
    ID3D11ShaderResourceView *srv = nullptr;
    int w = 0, h = 0;
};

std::map<unsigned, Entry> s_entries;
std::map<unsigned long long, Tex> s_tex;   /* entry << 32 | tex; srv NULL: failed */
ID3D11Device *s_dev;

uint32_t rd32(const unsigned char *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* texture `tex` of the XPR as RGBA rows; false when it is not there, not
 * w x h, or not P8 / A8 */
bool decode(const unsigned char *b, size_t n, int tex, int w, int h, unsigned char *rgba)
{
    if (n < 16 || memcmp(b, "XPR0", 4) != 0) return false;
    uint32_t hs = rd32(b + 8);
    if (hs < 16 || hs > n) return false;
    size_t o = 12;
    int k = 0;
    while (o + 4 <= hs) {
        uint32_t common = rd32(b + o);
        if (common == 0xFFFFFFFFu) break;
        uint32_t type = (common >> 16) & 7;
        if (type == 3) { o += 12; continue; }   /* a palette */
        if (type != 4 || o + 20 > hs) return false;
        if (k++ != tex) { o += 20; continue; }
        uint32_t data = rd32(b + o + 4), fmt = rd32(b + o + 12);
        uint32_t cf = (fmt >> 8) & 0xFF, tw = 1u << ((fmt >> 20) & 15), th = 1u << ((fmt >> 24) & 15);
        if ((int)tw != w || (int)th != h) return false;
        size_t at = (size_t)hs + data, px = (size_t)w * h;
        if (at + px > n) return false;
        unsigned char *lin = (unsigned char *)malloc(px);
        if (!lin) return false;
        xbox_unswizzle_rect(lin, b + at, (uint32_t)w, (uint32_t)h, 1);
        bool ok = true;
        if (cf == 0x0B) {   /* P8: the palette is the next resource */
            size_t po = o + 20;
            if (po + 12 > hs || ((rd32(b + po) >> 16) & 7) != 3) ok = false;
            size_t pal = ok ? (size_t)hs + rd32(b + po + 4) : 0;
            if (ok && pal + 1024 > n) ok = false;
            for (size_t i = 0; ok && i < px; ++i) {
                const unsigned char *c = b + pal + lin[i] * 4;   /* B G R A */
                rgba[i * 4 + 0] = c[2]; rgba[i * 4 + 1] = c[1]; rgba[i * 4 + 2] = c[0]; rgba[i * 4 + 3] = c[3];
            }
        } else if (cf == 0x19) {   /* A8 */
            for (size_t i = 0; i < px; ++i) { rgba[i * 4] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = 255; rgba[i * 4 + 3] = lin[i]; }
        } else ok = false;
        free(lin);
        return ok;
    }
    return false;
}

ID3D11ShaderResourceView *upload(ID3D11Device *dev, int w, int h, const unsigned char *rgba)
{
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = (UINT)w; d.Height = (UINT)h; d.MipLevels = 1; d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_IMMUTABLE; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA s = {};
    s.pSysMem = rgba; s.SysMemPitch = (UINT)w * 4;
    ID3D11Texture2D *t = nullptr;
    if (FAILED(dev->CreateTexture2D(&d, &s, &t)) || !t) return nullptr;
    ID3D11ShaderResourceView *v = nullptr;
    D3D11_SHADER_RESOURCE_VIEW_DESC sd = {};
    sd.Format = d.Format; sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sd.Texture2D.MipLevels = 1;
    HRESULT hr = dev->CreateShaderResourceView(t, &sd, &v);
    t->Release();
    return SUCCEEDED(hr) ? v : nullptr;
}

} /* namespace */

void ui_sprites_release(void)
{
    for (auto &t : s_tex) if (t.second.srv) t.second.srv->Release();
    s_tex.clear();
    s_dev = nullptr;
}

UiSprite ui_sprite(unsigned entry, int tex, int w, int h)
{
    UiSprite r = { 0, w, h };
    ID3D11Device *dev = d3d8_GetD3D11Device();
    if (!dev) return r;
    if (dev != s_dev) { ui_sprites_release(); s_dev = dev; }
    unsigned long long key = (unsigned long long)entry << 32 | (unsigned)tex;
    auto it = s_tex.find(key);
    if (it == s_tex.end()) {
        Tex t;
        Entry &e = s_entries[entry];
        if (!e.tried) { e.tried = true; e.data = doa3_loadfile_entry(entry, &e.n); }
        if (e.data && w > 0 && h > 0 && w <= 1024 && h <= 1024) {
            unsigned char *rgba = (unsigned char *)malloc((size_t)w * h * 4);
            if (rgba && decode(e.data, e.n, tex, w, h, rgba)) { t.srv = upload(dev, w, h, rgba); t.w = w; t.h = h; }
            free(rgba);
        }
        it = s_tex.emplace(key, t).first;
    }
    if (it->second.srv) r.id = (ImTextureID)(uintptr_t)it->second.srv;
    return r;
}

/* rollback.457: an A8 texture with a black outline `radius` texels wide baked
 * in (outline alpha 220 / 255), for the netplay name tags: one draw, so a
 * translucent tag does not show its outline through the letters. */
UiSprite ui_sprite_outlined(unsigned entry, int tex, int w, int h, int radius)
{
    UiSprite r = { 0, w, h };
    ID3D11Device *dev = d3d8_GetD3D11Device();
    if (!dev || radius < 0 || radius > 4) return r;
    if (dev != s_dev) { ui_sprites_release(); s_dev = dev; }
    unsigned long long key = (unsigned long long)entry << 32 | 0x80000000u | (unsigned)radius << 16 | (unsigned)tex;
    auto it = s_tex.find(key);
    if (it == s_tex.end()) {
        Tex t;
        Entry &e = s_entries[entry];
        if (!e.tried) { e.tried = true; e.data = doa3_loadfile_entry(entry, &e.n); }
        if (e.data && w > 0 && h > 0 && w <= 1024 && h <= 1024) {
            size_t px = (size_t)w * h;
            unsigned char *rgba = (unsigned char *)malloc(px * 4), *out = (unsigned char *)malloc(px * 4);
            if (rgba && out && decode(e.data, e.n, tex, w, h, rgba)) {
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x) {
                        int d = 0;
                        for (int dy = -radius; dy <= radius; ++dy)
                            for (int dx = -radius; dx <= radius; ++dx) {
                                int xx = x + dx, yy = y + dy;
                                if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                                if (dx * dx + dy * dy > radius * radius + radius) continue;
                                int a = rgba[((size_t)yy * w + xx) * 4 + 3];
                                if (a > d) d = a;
                            }
                        float g = rgba[((size_t)y * w + x) * 4 + 3] / 255.0f;
                        float o = d / 255.0f * (220.0f / 255.0f);
                        float a = g + o * (1.0f - g);
                        unsigned char c = a > 0.0f ? (unsigned char)(255.0f * g / a + 0.5f) : 0;
                        unsigned char *q = out + ((size_t)y * w + x) * 4;
                        q[0] = q[1] = q[2] = c;
                        q[3] = (unsigned char)(a * 255.0f + 0.5f);
                    }
                t.srv = upload(dev, w, h, out); t.w = w; t.h = h;
            }
            free(rgba); free(out);
        }
        it = s_tex.emplace(key, t).first;
    }
    if (it->second.srv) r.id = (ImTextureID)(uintptr_t)it->second.srv;
    return r;
}
