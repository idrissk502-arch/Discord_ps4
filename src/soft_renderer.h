#pragma once

// Tiny CPU rasteriser for Dear ImGui draw data
// Replaces imgui_impl_sdlrenderer2 (which isn't ported)
#include <SDL.h>
#include "imgui.h"

#include <cstdint>
#include <cstddef>
#include <cstdlib>

namespace {
template <typename T>
inline T sr_min(T a, T b) { return a < b ? a : b; }

template <typename T>
inline T sr_max(T a, T b) { return a > b ? a : b; }

inline float sr_fabs(float x) {
    return x < 0.0f ? -x : x;
}

inline int sr_floor_int(float x) {
    int i = (int)x;
    return (x < (float)i) ? (i - 1) : i;
}

inline int sr_ceil_int(float x) {
    int i = (int)x;
    return (x > (float)i) ? (i + 1) : i;
}

inline int sr_round_int(float x) {
    return (x >= 0.0f) ? (int)(x + 0.5f) : (int)(x - 0.5f);
}
}

struct SoftColor {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
    uint8_t a = 255;
};

class SoftRenderer {
public:
    ~SoftRenderer() {
        Shutdown();
    }

    bool Init(SDL_Renderer* renderer, int width, int height) {
        Shutdown();
        m_renderer = renderer;
        m_w = width;
        m_h = height;
        if (m_w <= 0 || m_h <= 0) return false;

        m_fbCount = (size_t)width * (size_t)height;
        m_fb = (uint32_t*)std::malloc(m_fbCount * sizeof(uint32_t));
        if (!m_fb) {
            m_fbCount = 0;
            return false;
        }
        for (size_t i = 0; i < m_fbCount; ++i) {
            m_fb[i] = 0xFF000000u;
        }

        m_tex = SDL_CreateTexture(
            renderer,
            SDL_PIXELFORMAT_ABGR8888,
            SDL_TEXTUREACCESS_STREAMING,
            width,
            height
        );
        if (!m_tex) return false;

        ImGuiIO& io = ImGui::GetIO();
        unsigned char* px = nullptr;
        int fw = 0, fh = 0;
        io.Fonts->GetTexDataAsAlpha8(&px, &fw, &fh);
        m_font = px;
        m_fw = fw;
        m_fh = fh;
        io.Fonts->SetTexID((ImTextureID)(intptr_t)m_tex);
        io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
        return m_font != nullptr;
    }

    void Shutdown() {
        if (m_tex) {
            SDL_DestroyTexture(m_tex);
            m_tex = nullptr;
        }
        if (m_fb) {
            std::free(m_fb);
            m_fb = nullptr;
            m_fbCount = 0;
        }
    }

    static uint64_t Fnv(uint64_t h, const void* data, size_t len) {
        if (!data || len == 0) return h;
        const unsigned char* p = (const unsigned char*)data;
        for (size_t i = 0; i < len; ++i) {
            h ^= p[i];
            h *= 1099511628211ULL;
        }
        return h;
    }

    static uint64_t HashDrawData(const ImDrawData* dd) {
        if (!dd) return 0;
        uint64_t h = 14695981039346656037ULL;
        for (int n = 0; n < dd->CmdListsCount; ++n) {
            const ImDrawList* cl = dd->CmdLists[n];
            if (!cl) continue;
            if (!cl->VtxBuffer.empty()) {
                h = Fnv(h, cl->VtxBuffer.Data, (size_t)cl->VtxBuffer.Size * sizeof(ImDrawVert));
            }
            if (!cl->IdxBuffer.empty()) {
                h = Fnv(h, cl->IdxBuffer.Data, (size_t)cl->IdxBuffer.Size * sizeof(ImDrawIdx));
            }
            for (int i = 0; i < cl->CmdBuffer.Size; ++i) {
                const ImDrawCmd& c = cl->CmdBuffer[i];
                h = Fnv(h, &c.ClipRect, sizeof(c.ClipRect));
                h = Fnv(h, &c.VtxOffset, sizeof(c.VtxOffset));
                h = Fnv(h, &c.IdxOffset, sizeof(c.IdxOffset));
                h = Fnv(h, &c.ElemCount, sizeof(c.ElemCount));
            }
        }
        return h;
    }

    bool Render(ImDrawData* dd) {
        if (!dd || dd->CmdListsCount == 0 || m_w <= 0 || m_h <= 0 || !m_fb) {
            return false;
        }

        const uint64_t h = HashDrawData(dd);
        if (m_hashValid && h == m_hash) {
            return true;
        }
        m_hash = h;
        m_hashValid = true;

        for (size_t i = 0; i < m_fbCount; ++i) {
            m_fb[i] = 0xFF000000u;
        }

        for (int n = 0; n < dd->CmdListsCount; ++n) {
            const ImDrawList* cl = dd->CmdLists[n];
            if (!cl) continue;
            for (int i = 0; i < cl->CmdBuffer.Size; ++i) {
                const ImDrawCmd& cmd = cl->CmdBuffer[i];
                if (cmd.UserCallback) continue;

                const int cx0 = sr_max(0, sr_floor_int(cmd.ClipRect.x));
                const int cy0 = sr_max(0, sr_floor_int(cmd.ClipRect.y));
                const int cx1 = sr_min(m_w, sr_ceil_int(cmd.ClipRect.z));
                const int cy1 = sr_min(m_h, sr_ceil_int(cmd.ClipRect.w));
                if (cx0 >= cx1 || cy0 >= cy1) continue;

                const ImDrawIdx* idx = cl->IdxBuffer.Data + cmd.IdxOffset;
                const ImDrawVert* vtx = cl->VtxBuffer.Data + cmd.VtxOffset;
                for (unsigned int k = 0; k + 2 < cmd.ElemCount; k += 3) {
                    Tri(vtx[idx[k]], vtx[idx[k + 1]], vtx[idx[k + 2]], cx0, cy0, cx1, cy1);
                }
            }
        }
        return true;
    }

    void Present() {
        if (!m_tex || !m_renderer || !m_fb) return;
        SDL_UpdateTexture(m_tex, nullptr, m_fb, m_w * (int)sizeof(uint32_t));
        SDL_RenderCopy(m_renderer, m_tex, nullptr, nullptr);
        SDL_RenderPresent(m_renderer);
    }

    void Clear(uint32_t* fb, int fb_w, int fb_h, const SoftColor& col) {
        if (!fb || fb_w <= 0 || fb_h <= 0) return;
        const uint32_t packed = 0xFF000000u |
                                ((uint32_t)col.b << 16) |
                                ((uint32_t)col.g << 8) |
                                (uint32_t)col.r;
        const size_t total = (size_t)fb_w * (size_t)fb_h;
        for (size_t i = 0; i < total; ++i) {
            fb[i] = packed;
        }
    }

    void DrawRect(uint32_t* fb, int fb_w, int fb_h,
                  int x, int y, int w, int h, const SoftColor& col) {
        if (!fb || w <= 0 || h <= 0 || fb_w <= 0 || fb_h <= 0) return;

        const int x0 = sr_max(0, x);
        const int y0 = sr_max(0, y);
        const int x1 = sr_min(fb_w, x + w);
        const int y1 = sr_min(fb_h, y + h);
        if (x0 >= x1 || y0 >= y1) return;

        const int sa = col.a;
        if (sa <= 0) return;

        for (int py = y0; py < y1; ++py) {
            uint32_t* row = fb + (size_t)py * (size_t)fb_w;
            for (int px = x0; px < x1; ++px) {
                Blend(row[px], (int)col.r, (int)col.g, (int)col.b, sa);
            }
        }
    }

    void DrawRect(int x, int y, int w, int h, const SoftColor& col) {
        if (!m_fb || m_w <= 0 || m_h <= 0) return;
        DrawRect(m_fb, m_w, m_h, x, y, w, h, col);
        m_hashValid = false;
    }

    const uint32_t* Pixels() const {
        return m_fb;
    }

private:
    SDL_Renderer* m_renderer = nullptr;
    SDL_Texture* m_tex = nullptr;
    int m_w = 0, m_h = 0;
    uint32_t* m_fb = nullptr;
    size_t m_fbCount = 0;
    const unsigned char* m_font = nullptr;
    int m_fw = 0, m_fh = 0;
    uint64_t m_hash = 0;
    bool m_hashValid = false;

    int Sample(float tu, float tv) const {
        if (!m_font || m_fw <= 0 || m_fh <= 0) return 255;
        const float fx = tu * (float)m_fw - 0.5f;
        const float fy = tv * (float)m_fh - 0.5f;
        const int ix = sr_floor_int(fx);
        const int iy = sr_floor_int(fy);
        const float tx = fx - (float)ix;
        const float ty = fy - (float)iy;

        auto T = [&](int xx, int yy) -> float {
            xx = sr_min(sr_max(xx, 0), m_fw - 1);
            yy = sr_min(sr_max(yy, 0), m_fh - 1);
            return (float)m_font[(size_t)yy * (size_t)m_fw + (size_t)xx];
        };

        const float top = T(ix, iy) * (1.0f - tx) + T(ix + 1, iy) * tx;
        const float bot = T(ix, iy + 1) * (1.0f - tx) + T(ix + 1, iy + 1) * tx;
        const float v = top * (1.0f - ty) + bot * ty;
        return sr_min(255, sr_max(0, sr_round_int(v)));
    }

    static inline int Clamp255(float v) {
        return v < 0.0f ? 0 : (v > 255.0f ? 255 : sr_round_int(v));
    }

    static inline void Blend(uint32_t& d, int r, int g, int b, int sa) {
        if (sa >= 255) {
            d = 0xFF000000u | ((uint32_t)(b & 0xFF) << 16) | ((uint32_t)(g & 0xFF) << 8) | (uint32_t)(r & 0xFF);
            return;
        }
        const int inv = 255 - sa;
        const int dr = (int)(d & 255u);
        const int dg = (int)((d >> 8) & 255u);
        const int db = (int)((d >> 16) & 255u);
        const int orr = (r * sa + dr * inv) / 255;
        const int og = (g * sa + dg * inv) / 255;
        const int ob = (b * sa + db * inv) / 255;
        d = 0xFF000000u | ((uint32_t)(ob & 0xFF) << 16) | ((uint32_t)(og & 0xFF) << 8) | (uint32_t)(orr & 0xFF);
    }

    void Tri(const ImDrawVert& a, const ImDrawVert& b, const ImDrawVert& c,
             int cx0, int cy0, int cx1, int cy1) {
        const float bx = b.pos.x - a.pos.x;
        const float by = b.pos.y - a.pos.y;
        const float ccx = c.pos.x - a.pos.x;
        const float ccy = c.pos.y - a.pos.y;
        const float area = bx * ccy - ccx * by;
        if (sr_fabs(area) < 1e-6f) return;
        const float inv = 1.0f / area;

        const float minY = sr_min(a.pos.y, sr_min(b.pos.y, c.pos.y));
        const float maxY = sr_max(a.pos.y, sr_max(b.pos.y, c.pos.y));
        const int ys = sr_max(cy0, sr_floor_int(minY));
        const int ye = sr_min(cy1, sr_ceil_int(maxY));
        if (ys >= ye) return;

        const bool colEq = (a.col == b.col && a.col == c.col);
        const bool uvEq = (a.uv.x == b.uv.x && a.uv.x == c.uv.x &&
                           a.uv.y == b.uv.y && a.uv.y == c.uv.y);

        auto grad = [&](float fa, float fb, float fc) {
            const float gx = ((fb - fa) * ccy - (fc - fa) * by) * inv;
            const float gy = (bx * (fc - fa) - ccx * (fb - fa)) * inv;
            struct Grad { float x, y; };
            return Grad{gx, gy};
        };

        auto chan = [](ImU32 col, int sh) -> float {
            return (float)((col >> sh) & 0xFFu);
        };

        float drx = 0, dry = 0, dgx = 0, dgy = 0, dbx = 0, dby = 0, dax = 0, day = 0;
        if (!colEq) {
            auto gr = grad(chan(a.col, 0), chan(b.col, 0), chan(c.col, 0));
            auto gg = grad(chan(a.col, 8), chan(b.col, 8), chan(c.col, 8));
            auto gb = grad(chan(a.col, 16), chan(b.col, 16), chan(c.col, 16));
            auto ga = grad(chan(a.col, 24), chan(b.col, 24), chan(c.col, 24));
            drx = gr.x; dry = gr.y;
            dgx = gg.x; dgy = gg.y;
            dbx = gb.x; dby = gb.y;
            dax = ga.x; day = ga.y;
        }

        float dux = 0, duy = 0, dvx = 0, dvy = 0;
        int constTa = 255;
        if (uvEq) {
            constTa = Sample(a.uv.x, a.uv.y);
        } else {
            auto gu = grad(a.uv.x, b.uv.x, c.uv.x);
            auto gv = grad(a.uv.y, b.uv.y, c.uv.y);
            dux = gu.x; duy = gu.y;
            dvx = gv.x; dvy = gv.y;
        }

        const int cr = (int)chan(a.col, 0);
        const int cg = (int)chan(a.col, 8);
        const int cb = (int)chan(a.col, 16);
        const int ca = (int)chan(a.col, 24);
        const int constSa = (ca * constTa) / 255;

        const ImVec2 p[3] = {a.pos, b.pos, c.pos};
        for (int y = ys; y < ye; ++y) {
            const float yc = (float)y + 0.5f;
            float xmin = 1e30f, xmax = -1e30f;
            for (int e = 0; e < 3; ++e) {
                const ImVec2& P = p[e];
                const ImVec2& Q = p[(e + 1) % 3];
                if ((P.y <= yc && yc < Q.y) || (Q.y <= yc && yc < P.y)) {
                    const float t = (yc - P.y) / (Q.y - P.y);
                    const float x = P.x + t * (Q.x - P.x);
                    xmin = sr_min(xmin, x);
                    xmax = sr_max(xmax, x);
                }
            }
            if (xmin > xmax) continue;
            const int xs = sr_max(cx0, sr_floor_int(xmin));
            const int xe = sr_min(cx1, sr_ceil_int(xmax));
            if (xs >= xe) continue;

            uint32_t* row = &m_fb[(size_t)y * (size_t)m_w];

            if (colEq && uvEq) {
                if (constSa >= 255) {
                    const uint32_t full = 0xFF000000u | ((uint32_t)(cb & 0xFF) << 16) |
                                          ((uint32_t)(cg & 0xFF) << 8) | (uint32_t)(cr & 0xFF);
                    for (int x = xs; x < xe; ++x) {
                        row[x] = full;
                    }
                } else if (constSa > 0) {
                    for (int x = xs; x < xe; ++x) {
                        Blend(row[x], cr, cg, cb, constSa);
                    }
                }
                continue;
            }

            const float ddy = yc - a.pos.y;
            for (int x = xs; x < xe; ++x) {
                const float ddx = ((float)x + 0.5f) - a.pos.x;
                int r = cr, g = cg, bl = cb, al = ca;
                if (!colEq) {
                    r = Clamp255(chan(a.col, 0) + drx * ddx + dry * ddy);
                    g = Clamp255(chan(a.col, 8) + dgx * ddx + dgy * ddy);
                    bl = Clamp255(chan(a.col, 16) + dbx * ddx + dby * ddy);
                    al = Clamp255(chan(a.col, 24) + dax * ddx + day * ddy);
                }
                const int ta = uvEq ? constTa : Sample(a.uv.x + dux * ddx + duy * ddy,
                                                       a.uv.y + dvx * ddx + dvy * ddy);
                const int sa = (al * ta) / 255;
                if (sa > 0) Blend(row[x], r, g, bl, sa);
            }
        }
    }
};
