#pragma once
// Native PS4 controller input via libScePad / libSceUserService
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "imgui.h"
#include "logger.h"

#ifndef LOGI
#define LOGI(...) do { std::fprintf(stderr, "[INFO] "); std::fprintf(stderr, __VA_ARGS__); std::fprintf(stderr, "\n"); } while (0)
#endif

extern "C" {
int scePadInit(void);
int scePadOpen(int userId, int type, int index, const void* param);
int scePadReadState(int handle, void* data);
int sceUserServiceInitialize(const void* param);
int sceUserServiceGetInitialUser(int* userId);
}

class PadInput {
public:
    bool Init() {
        const int rcInit = sceUserServiceInitialize(nullptr);
        int user = 0;
        const int rcUser = sceUserServiceGetInitialUser(&user);
        const int rcPad = scePadInit();
        m_handle = scePadOpen(user, 0, 0, nullptr);
        LOGI("Pad init: userInit=%d getUser=%d(user=%d) padInit=%d handle=%d",
             rcInit, rcUser, user, rcPad, m_handle);
        return m_handle >= 0;
    }

    void Poll(ImGuiIO& io) {
        if (m_handle < 0) return;
        alignas(8) unsigned char data[512];
        std::memset(data, 0, sizeof(data));
        const int rc = scePadReadState(m_handle, data);
        if (rc != 0) return;

        uint32_t b = 0;
        std::memcpy(&b, data, sizeof(b));
        if (b != m_lastButtons) {
            LOGI("Pad buttons: 0x%08x", (unsigned)b);
            m_lastButtons = b;
        }

        const float lx = (static_cast<float>(data[6]) - 128.0f) / 128.0f;
        const float ly = (static_cast<float>(data[7]) - 128.0f) / 128.0f;
        Stick(io, ImGuiKey_GamepadLStickLeft,  -lx);
        Stick(io, ImGuiKey_GamepadLStickRight,  lx);
        Stick(io, ImGuiKey_GamepadLStickUp,    -ly);
        Stick(io, ImGuiKey_GamepadLStickDown,   ly);
    }

private:
    int m_handle = -1;
    uint32_t m_lastButtons = 0;

    static void Stick(ImGuiIO& io, ImGuiKey key, float v) {
        const float dead = 0.25f;
        float n = (v - dead) / (1.0f - dead);
        if (n < 0.0f) n = 0.0f;
        if (n > 1.0f) n = 1.0f;
        io.AddKeyAnalogEvent(key, n > 0.0f, n);
    }
};
