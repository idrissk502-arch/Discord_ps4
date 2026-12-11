#include <SDL2/SDL.h>
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "soft_renderer.h"

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>

#if defined(__has_include)
#  if __has_include("pad_input.h")
#    include "pad_input.h"
#  endif
#endif

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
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

    SDL_Renderer* renderer = SDL_CreateRenderer(
        window,
        -1,
        SDL_RENDERER_SOFTWARE
    );
    if (!renderer) {
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float)kWidth, (float)kHeight);

    ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);

    SoftRenderer soft_renderer;
    if (!soft_renderer.Init(renderer, kWidth, kHeight)) {
        ImGui_ImplSDL2_Shutdown();
        ImGui::DestroyContext();
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT) {
                running = false;
            }
        }

        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("Discord PS4");
        ImGui::Text("Ready");
        ImGui::End();

        ImGui::Render();
        soft_renderer.Render(ImGui::GetDrawData());
        soft_renderer.Present();
    }

    soft_renderer.Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
