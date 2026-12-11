#pragma once
// Tiny CPU rasteriser for Dear ImGui draw data.
// Replaces imgui_impl_sdlrenderer2 (which needs SDL 2.0.17+ / SDL_RenderGeometry).
#include <SDL.h>
#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <vector>

class SoftRenderer {
public:
    bool Init(SDL_Renderer* renderer, int width, int height) {
        m_renderer = renderer;
        m_w = width;
        m_h = height;
        m_fb.assign((size_t)width * (size_t)height, 0xFF000000u);
        m_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                  SDL_TEXTUREACCESS_STREAMING, width, height);
        if (!m_tex) return false;

        ImGuiIO& io = ImGui::GetIO();
        unsigned char* px = nullptr;
        int fw = 0, fh = 0;
        io.Fonts->GetTexDataAsAlpha8(&px, &fw, &fh);
        m_font = px;
        m_fw = fw;
        m_fh = fh;
        io.Fonts->SetTexID((ImTextureID)(intptr_t)1);
        io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
        return m_font != nullptr;
    }

    void Shutdown() {
        if (m_tex) {
            SDL_DestroyTexture(m_tex);
            m_tex = nullptr;
        }
    }

    // Returns true if the frame changed and was rasterised (then call Present()).
    bool Render(ImDrawData* dd) {
        const uint64_t h = HashDrawData(dd);
        if (m_hashValid && h == m_hash) return false;
        m_hash = h;
        m_hashValid = true;

        std::fill(m_fb.begin(), m_fb.end(), 0xFF1F2024u);

        for (int n = 0; n < dd->CmdListsCount; ++n) {
            const ImDrawList* cl = dd->CmdLists[n];
            for (int i = 0; i < cl->CmdBuffer.Size; ++i) {
                const ImDrawCmd& cmd = cl->CmdBuffer[i];
                if (cmd.UserCallback) continue;
                const int cx0 = std::max(0, (int)std::floor(cmd.ClipRect.x));
                const int cy0 = std::max(0, (int)std::floor(cmd.ClipRect.y));
                const int cx1 = std::min(m_w, (int)std::ceil(cmd.ClipRect.z));
                const int cy1 = std::min(m_h, (int)std::ceil(cmd.ClipRect.w));
                if (cx0 >= cx1 || cy0 >= cy1) continue;
                const ImDrawIdx* idx = cl->IdxBuffer.Data + cmd.IdxOffset;
                const ImDrawVert* vtx = cl->VtxBuffer.Data + cmd.VtxOffset;
                for (unsigned int k = 0; k + 2 < cmd.ElemCount; k += 3)
                    Tri(vtx[idx[k]], vtx[idx[k + 1]], vtx[idx[k + 2]], cx0, cy0, cx1, cy1);
            }
        }
        return true;
    }

    void Present() {
        SDL_UpdateTexture(m_tex, nullptr, m_fb.data(), m_w * (int)sizeof(uint32_t));
        SDL_RenderCopy(m_renderer, m_tex, nullptr, nullptr);
        SDL_RenderPresent(m_renderer);
    }

    const std::vector<uint32_t>& Pixels() const { return m_fb; }

private:
    SDL_Renderer* m_renderer = nullptr;
    SDL_Texture* m_tex = nullptr;
    int m_w = 0, m_h = 0;
    std::vector<uint32_t> m_fb;
    const unsigned char* m_font = nullptr;
    int m_fw = 0, m_fh = 0;
    uint64_t m_hash = 0;
    bool m_hashValid = false;

    static uint64_t Fnv(uint64_t h, const void* data, size_t len) {
        const unsigned char* p = (const unsigned char*)data;
        for (size_t i = 0; i < len; ++i) {
            h ^= p[i];
            h *= 1099511628211ULL;
        }
        return h;
    }

    static uint64_t HashDrawData(const ImDrawData* dd) {
        uint64_t h = 1469598103934665603ULL;
        for (int n = 0; n < dd->CmdListsCount; ++n) {
            const ImDrawList* cl = dd->CmdLists[n];
            h = Fnv(h, cl->VtxBuffer.Data, (size_t)cl->VtxBuffer.Size * sizeof(ImDrawVert));
            h = Fnv(h, cl->IdxBuffer.Data, (size_t)cl->IdxBuffer.Size * sizeof(ImDrawIdx));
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

    // Bilinear sample of the alpha8 font atlas, texel coordinates in, 0..255 out.
    int Sample(float tu, float tv) const {
        const float fx = tu - 0.5f, fy = tv - 0.5f;
        const int ix = (int)std::floor(fx), iy = (int)std::floor(fy);
        const float tx = fx - (float)ix, ty = fy - (float)iy;
        auto T = [&](int xx, int yy) -> float {
            xx = std::min(std::max(xx, 0), m_fw - 1);
            yy = std::min(std::max(yy, 0), m_fh - 1);
            return (float)m_font[(size_t)yy * (size_t)m_fw + (size_t)xx];
        };
        const float top = T(ix, iy) * (1.0f - tx) + T(ix + 1, iy) * tx;
        const float bot = T(ix, iy + 1) * (1.0f - tx) + T(ix + 1, iy + 1) * tx;
        const float v = top * (1.0f - ty) + bot * ty;
        return std::min(255, std::max(0, (int)(v + 0.5f)));
    }

    static inline int Clamp255(float v) {
        return v < 0.0f ? 0 : (v > 255.0f ? 255 : (int)(v + 0.5f));
    }

    static inline void Blend(uint32_t& d, int r, int g, int b, int sa) {
        if (sa >= 255) {
            d = 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
            return;
        }
        const int inv = 255 - sa;
        const int dr = (int)((d >> 16) & 255u);
        const int dg = (int)((d >> 8) & 255u);
        const int db = (int)(d & 255u);
        const int orr = (r * sa + dr * inv + 127) / 255;
        const int og = (g * sa + dg * inv + 127) / 255;
        const int ob = (b * sa + db * inv + 127) / 255;
        d = 0xFF000000u | ((uint32_t)orr << 16) | ((uint32_t)og << 8) | (uint32_t)ob;
    }

    void Tri(const ImDrawVert& a, const ImDrawVert& b, const ImDrawVert& c,
             int cx0, int cy0, int cx1, int cy1) {
        const float bx = b.pos.x - a.pos.x, by = b.pos.y - a.pos.y;
        const float ccx = c.pos.x - a.pos.x, ccy = c.pos.y - a.pos.y;
        const float area = bx * ccy - ccx * by;
        if (std::fabs(area) < 1e-6f) return;
        const float inv = 1.0f / area;

        const float minY = std::min(a.pos.y, std::min(b.pos.y, c.pos.y));
        const float maxY = std::max(a.pos.y, std::max(b.pos.y, c.pos.y));
        const int ys = std::max(cy0, (int)std::ceil(minY - 0.5f));
        const int ye = std::min(cy1, (int)std::ceil(maxY - 0.5f));
        if (ys >= ye) return;

        const bool colEq = (a.col == b.col) && (b.col == c.col);
        const bool uvEq = (a.uv.x == b.uv.x) && (a.uv.y == b.uv.y) &&
                          (a.uv.x == c.uv.x) && (a.uv.y == c.uv.y);

        auto grad = [&](float fa, float fb, float fc, float& gx, float& gy) {
            gx = ((fb - fa) * ccy - (fc - fa) * by) * inv;
            gy = (bx * (fc - fa) - ccx * (fb - fa)) * inv;
        };
        auto chan = [](ImU32 col, int shift) -> float { return (float)((col >> shift) & 255u); };

        float drx = 0, dry = 0, dgx = 0, dgy = 0, dbx = 0, dby = 0, dax = 0, day = 0;
        float dux = 0, duy = 0, dvx = 0, dvy = 0;
        if (!colEq) {
            grad(chan(a.col, 0), chan(b.col, 0), chan(c.col, 0), drx, dry);
            grad(chan(a.col, 8), chan(b.col, 8), chan(c.col, 8), dgx, dgy);
            grad(chan(a.col, 16), chan(b.col, 16), chan(c.col, 16), dbx, dby);
            grad(chan(a.col, 24), chan(b.col, 24), chan(c.col, 24), dax, day);
        }
        const float au = a.uv.x * (float)m_fw, av = a.uv.y * (float)m_fh;
        int constTa = 255;
        if (uvEq) {
            constTa = Sample(au, av);
        } else {
            grad(au, b.uv.x * (float)m_fw, c.uv.x * (float)m_fw, dux, duy);
            grad(av, b.uv.y * (float)m_fh, c.uv.y * (float)m_fh, dvx, dvy);
        }

        const int cr = (int)((a.col >> 0) & 255u);
        const int cg = (int)((a.col >> 8) & 255u);
        const int cb = (int)((a.col >> 16) & 255u);
        const int ca = (int)((a.col >> 24) & 255u);
        const int constSa = ca * constTa / 255;
        const uint32_t packed = 0xFF000000u | ((uint32_t)cr << 16) | ((uint32_t)cg << 8) | (uint32_t)cb;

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
                    xmin = std::min(xmin, x);
                    xmax = std::max(xmax, x);
                }
            }
            if (xmin > xmax) continue;
            const int xs = std::max(cx0, (int)std::ceil(xmin - 0.5f));
            const int xe = std::min(cx1, (int)std::ceil(xmax - 0.5f));
            if (xs >= xe) continue;
            uint32_t* row = &m_fb[(size_t)y * (size_t)m_w];

            if (colEq && uvEq) {
                if (constSa >= 255) {
                    std::fill(row + xs, row + xe, packed);
                } else if (constSa > 0) {
                    for (int x = xs; x < xe; ++x) Blend(row[x], cr, cg, cb, constSa);
                }
                continue;
            }

            const float ddy = yc - a.pos.y;
            for (int x = xs; x < xe; ++x) {
                const float ddx = ((float)x + 0.5f) - a.pos.x;
                int r = cr, g = cg, bl = cb, al = ca;
                if (!colEq) {
                    r = Clamp255((float)((a.col >> 0) & 255u) + drx * ddx + dry * ddy);
                    g = Clamp255((float)((a.col >> 8) & 255u) + dgx * ddx + dgy * ddy);
                    bl = Clamp255((float)((a.col >> 16) & 255u) + dbx * ddx + dby * ddy);
                    al = Clamp255((float)((a.col >> 24) & 255u) + dax * ddx + day * ddy);
                }
                const int ta = uvEq ? constTa
                                    : Sample(au + dux * ddx + duy * ddy, av + dvx * ddx + dvy * ddy);
                const int sa = al * ta / 255;
                if (sa > 0) Blend(row[x], r, g, bl, sa);
            }
        }
    }
};
