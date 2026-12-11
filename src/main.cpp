#include <SDL2/SDL.h>
#include <SDL2/SDL_opengles2.h>
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_opengl3.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

class Logger {
public:
    static Logger& Instance() {
        static Logger instance;
        return instance;
    }

    void Log(const char* fmt, ...) {
        char buf[512];
        va_list args;
        va_start(args, fmt);
        std::vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        lines_.push_back(std::string(buf));
    }

    const std::vector<std::string>& GetLines() const {
        return lines_;
    }

private:
    std::vector<std::string> lines_;
};

int main(int argc, char* argv[]) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        return -1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    SDL_Window* window = SDL_CreateWindow(
        "Discord PS4",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        1920, 1080,
        SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN
    );
    if (!window) {
        SDL_Quit();
        return -1;
    }

    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    if (!gl_context) {
        SDL_DestroyWindow(window);
        SDL_Quit();
        return -1;
    }
    SDL_GL_MakeCurrent(window, gl_context);
    SDL_GL_SetSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    io.FontGlobalScale = 1.6f;

    ImGui::StyleColorsDark();
    ImGui_ImplSDL2_InitForOpenGL(window, gl_context);
    ImGui_ImplOpenGL3_Init("#version 100");

    char botToken[128] = "";
    char channelId[64] = "";
    char messageInput[256] = "";
    bool connected = false;

    Logger::Instance().Log("Discord PS4 Client initialized.");
    Logger::Instance().Log("Enter your Bot Token and Channel ID to connect.");

    bool running = true;
    SDL_Event event;

    while (running) {
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if (event.type == SDL_QUIT) {
                running = false;
            }
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowPos(ImVec2(40, 40), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(1840, 1000), ImGuiCond_FirstUseEver);

        ImGui::Begin("Discord PS4 - HomeBrew Client", nullptr, ImGuiWindowFlags_NoCollapse);

        ImGui::Text("Connection Settings");
        ImGui::InputText("Bot Token", botToken, sizeof(botToken), ImGuiInputTextFlags_Password);
        ImGui::InputText("Channel ID", channelId, sizeof(channelId));

        if (ImGui::Button(connected ? "Disconnect" : "Connect", ImVec2(220, 50))) {
            if (!connected) {
                if (std::strlen(botToken) > 10 && std::strlen(channelId) > 5) {
                    connected = true;
                    Logger::Instance().Log("Connected to channel: %s", channelId);
                } else {
                    Logger::Instance().Log("Error: Please enter a valid Bot Token and Channel ID.");
                }
            } else {
                connected = false;
                Logger::Instance().Log("Disconnected.");
            }
        }

        ImGui::Separator();
        ImGui::Text("Chat & System Logs");

        ImGui::BeginChild("LogRegion", ImVec2(0, -80), true);
        for (const auto& line : Logger::Instance().GetLines()) {
            ImGui::TextWrapped("%s", line.c_str());
        }
        ImGui::EndChild();

        ImGui::InputText("##msg", messageInput, sizeof(messageInput));
        ImGui::SameLine();
        if (ImGui::Button("Send", ImVec2(180, 45))) {
            if (connected && std::strlen(messageInput) > 0) {
                Logger::Instance().Log("[You]: %s", messageInput);
                messageInput[0] = '\0';
            } else if (!connected) {
                Logger::Instance().Log("Error: Connect first before sending messages.");
            }
        }

        ImGui::End();

        ImGui::Render();
        glViewport(0, 0, 1920, 1080);
        glClearColor(0.118f, 0.129f, 0.141f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();

    SDL_GL_DeleteContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
