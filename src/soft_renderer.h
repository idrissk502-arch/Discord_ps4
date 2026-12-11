#pragma once

// Tiny CPU rasteriser for Dear ImGui draw data
// Replaces imgui_impl_sdlrenderer2 (which isn't ported)
#include <SDL.h>
#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <vector>

struct SoftColor {
    uint8_t r = 255;
    uint8_t g = 255;
    uint8_t b = 255;
    uint8_t a = 255;
};

class SoftRenderer {
public:
    bool Init(SDL_Renderer* renderer, int width, int height) {
        m_renderer = renderer;
        m_w = width;
        m_h = height;
        m_fb.assign((size_t)width * (size_t)height, 0xFF000000u);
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
    }

    bool Render(ImDrawData* dd) {
        if (!dd || dd->CmdListsCount == 0 || m_w <= 0 || m_h <= 0 || m_fb.empty()) {
            return false;
        }

        const uint64_t h = HashDrawData(dd);
        if (m_hashValid && h == m_hash) {
            return true;
        }
        m_hash = h;
        m_hashValid = true;

        std::fill(m_fb.begin(), m_fb.end(), 0xFF000000u);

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
                for (unsigned int k = 0; k + 2 < cmd.ElemCount; k += 3) {
                    Tri(vtx[idx[k]], vtx[idx[k + 1]], vtx[idx[k + 2]], cx0, cy0, cx1, cy1);
                }
            }
        }
        return true;
    }

    void Present() {
        if (!m_tex || !m_renderer || m_fb.empty()) return;
        SDL_UpdateTexture(m_tex, nullptr, m_fb.data(), m_w * (int)sizeof(uint32_t));
        SDL_RenderCopy(m_renderer, m_tex, nullptr
