#include <SDL2/SDL.h>
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "soft_renderer.h"

#include <cstdint>
#include <vector>

#if defined(__has_include)
#  if __has_include("pad_input.h")
#    include "pad_input.h"
#  endif
#endif

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        return 1;
    }

    const int kWidth = 1280;
    const int kHeight = 720;

    SDL_Window* window = SDL_CreateWindow(
        "Discord PS4",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        kWidth,
        kHeight,
        SDL_WINDOW_SHOWN
    );

    if (!window) {
        SDL_Quit();
        return 1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(static_cast<float>(kWidth), static_cast<float>(kHeight));
    ImGui::StyleColorsDark();

    ImGui_ImplSDL2_InitForOther(window);

    SoftRenderer renderer;
    std::vector<uint32_t> framebuffer(static_cast<size_t>(kWidth * kHeight), 0xFF1E1F22u);
    bool running = true;

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT) {
                running = false;
            }
        }

        renderer.Clear(
            framebuffer.data(),
            kWidth,
            kHeight,
            SoftColor{30, 31, 34, 255}
        );

        renderer.DrawRect(
            framebuffer.data(),
            kWidth,
            kHeight,
            24,
            24,
            240,
            kHeight - 48,
            SoftColor{43, 45, 49, 255}
        );

        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowPos(ImVec2(284.0f, 24.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(972.0f, static_cast<float>(kHeight - 48)), ImGuiCond_FirstUseEver);
        ImGui::Begin("Discord PS4");
        ImGui::Text("OpenOrbis / SDL2 + ImGui + SoftRenderer ready.");
        ImGui::End();

        ImGui::Render();

        SDL_Delay(16);
    }

    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
