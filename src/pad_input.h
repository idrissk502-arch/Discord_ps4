#pragma once
// Native PS4 controller input via libScePad (no SDL gamecontroller needed).
#include <cstdint>
#include <cstring>
#include "imgui.h"
#include "logger.h"

extern "C" {
int scePadInit(void);
int scePadOpen(int userId, int type, int index, const void* param);
int scePadReadState(int handle, void* data);
int sceUserServiceInitialize(const void* params);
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

        io.AddKeyEvent(ImGuiKey_GamepadDpadUp,    (b & 0x10) != 0);
        io.AddKeyEvent(ImGuiKey_GamepadDpadRight, (b & 0x20) != 0);
        io.AddKeyEvent(ImGuiKey_GamepadDpadDown,  (b & 0x40) != 0);
        io.AddKeyEvent(ImGuiKey_GamepadDpadLeft,  (b & 0x80) != 0);
        io.AddKeyEvent(ImGuiKey_GamepadFaceDown,  (b & 0x4000) != 0); // Cross
        io.AddKeyEvent(ImGuiKey_GamepadFaceRight, (b & 0x2000) != 0); // Circle
        io.AddKeyEvent(ImGuiKey_GamepadFaceLeft,  (b & 0x8000) != 0); // Square
        io.AddKeyEvent(ImGuiKey_GamepadFaceUp,    (b & 0x1000) != 0); // Triangle
        io.AddKeyEvent(ImGuiKey_GamepadL1,        (b & 0x400) != 0);
        io.AddKeyEvent(ImGuiKey_GamepadR1,        (b & 0x800) != 0);
        io.AddKeyEvent(ImGuiKey_GamepadStart,     (b & 0x8) != 0);

        const float lx = (static_cast<float>(data[4]) - 128.0f) / 127.0f;
        const float ly = (static_cast<float>(data[5]) - 128.0f) / 127.0f;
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
