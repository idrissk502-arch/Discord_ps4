// discord_ps4 - Step 1: SDL2 + Dear ImGui base UI (OpenOrbis PS4 Toolchain)
#include <time.h>
extern "C" int nanosleep(const struct timespec*, struct timespec*);
#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <csignal>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"

#include "logger.h"

static constexpr int SCREEN_W = 1920;
static constexpr int SCREEN_H = 1080;

struct Message {
    std::string author;
    std::string time;
    std::string text;
    ImVec4 color;
};
struct Channel {
    std::string name;
    std::vector<Message> messages;
};
struct Server {
    std::string name;
    std::vector<Channel> channels;
};

static std::vector<Server> g_servers;
static int g_selServer = 0;
static int g_selChannel = 0;
static char g_input[512] = "";
static bool g_scrollBottom = true;

static void BuildDummyData() {
    const ImVec4 blue(0.35f, 0.40f, 0.95f, 1), green(0.35f, 0.85f, 0.55f, 1),
        orange(0.98f, 0.70f, 0.25f, 1), pink(0.95f, 0.45f, 0.70f, 1);

    Server s1{"PS4 Homebrew", {}};
    s1.channels.push_back({"general", {
        {"Sony_Fan", "10:01", "Anyone tried the new OpenOrbis toolchain?", blue},
        {"DevGuy", "10:02", "Yes! Hello World built first try. SDL2 port works fine too.", green},
        {"Lumi", "10:05", "Dear ImGui with the software renderer is surprisingly usable.", orange},
        {"Sony_Fan", "10:06", "Nice, I want to make a Discord client next.", blue},
    }});
    s1.channels.push_back({"dev-help", {
        {"Lumi", "09:10", "Remember to flush your log files, crashes eat buffered output.", orange},
        {"DevGuy", "09:12", "Writing to /data works without a USB stick.", green},
    }});
    s1.channels.push_back({"showcase", {
        {"Pixel", "08:00", "Posted my first .pkg today!", pink},
    }});

    Server s2{"Gaming Squad", {}};
    s2.channels.push_back({"lobby", {
        {"Kai", "18:30", "Who is up for a match tonight?", green},
        {"Mia", "18:31", "Count me in!", pink},
    }});
    s2.channels.push_back({"memes", {
        {"Kai", "17:00", "This chat is a vibe.", green},
    }});

    Server s3{"Music Corner", {}};
    s3.channels.push_back({"now-playing", {
        {"DJ_Neo", "21:00", "Lo-fi beats all night.", blue},
    }});
    s3.channels.push_back({"recommendations", {
        {"Mia", "20:15", "Anyone know good synthwave playlists?", pink},
    }});

    g_servers.push_back(s1);
    g_servers.push_back(s2);
    g_servers.push_back(s3);
}

static void ApplyDiscordStyle() {
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = 0.0f;
    st.FrameRounding = 6.0f;
    st.ItemSpacing = ImVec2(10, 10);
    st.WindowPadding = ImVec2(16, 16);
    st.FramePadding = ImVec2(12, 10);
    st.ScrollbarSize = 14.0f;

    ImVec4* c = st.Colors;
    c[ImGuiCol_Text]            = ImVec4(0.86f, 0.87f, 0.88f, 1.0f);
    c[ImGuiCol_TextDisabled]    = ImVec4(0.58f, 0.60f, 0.64f, 1.0f);
    c[ImGuiCol_WindowBg]        = ImVec4(0.19f, 0.20f, 0.22f, 1.0f);
    c[ImGuiCol_ChildBg]         = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg]         = ImVec4(0.22f, 0.23f, 0.26f, 1.0f);
    c[ImGuiCol_FrameBgHovered]  = ImVec4(0.25f, 0.26f, 0.29f, 1.0f);
    c[ImGuiCol_FrameBgActive]   = ImVec4(0.28f, 0.29f, 0.33f, 1.0f);
    c[ImGuiCol_Button]          = ImVec4(0.345f, 0.396f, 0.949f, 1.0f);
    c[ImGuiCol_ButtonHovered]   = ImVec4(0.28f, 0.33f, 0.85f, 1.0f);
    c[ImGuiCol_ButtonActive]    = ImVec4(0.24f, 0.29f, 0.78f, 1.0f);
    c[ImGuiCol_Header]          = ImVec4(0.27f, 0.28f, 0.32f, 1.0f);
    c[ImGuiCol_HeaderHovered]   = ImVec4(0.30f, 0.32f, 0.36f, 1.0f);
    c[ImGuiCol_HeaderActive]    = ImVec4(0.345f, 0.396f, 0.949f, 1.0f);
    c[ImGuiCol_NavHighlight]    = ImVec4(0.345f, 0.396f, 0.949f, 1.0f);
    c[ImGuiCol_Separator]       = ImVec4(0.12f, 0.12f, 0.14f, 1.0f);
    c[ImGuiCol_ScrollbarBg]     = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab]   = ImVec4(0.10f, 0.10f, 0.12f, 1.0f);
}

static int g_focusedPanel = 0;
static const char* g_focusRequest = nullptr;

static void BeginPanel(const char* name, ImVec2 pos, ImVec2 size, ImVec4 bg) {
    ImGui::SetNextWindowPos(pos);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, bg);
    ImGui::Begin(name, nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                 ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                 ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoBringToFrontOnFocus);
}
static void EndPanel() {
    ImGui::End();
    ImGui::PopStyleColor();
}

static void DrawUI() {
    const float wServers = 300.0f, wChannels = 380.0f;
    const float wChat = SCREEN_W - wServers - wChannels;
    const float H = (float)SCREEN_H;

    if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)) {
        if (g_focusedPanel == 2) g_focusRequest = "Channels";
        else if (g_focusedPanel == 1) g_focusRequest = "Servers";
    }
    if (g_focusRequest) {
        ImGui::SetWindowFocus(g_focusRequest);
        g_focusRequest = nullptr;
    }

    Server& srv = g_servers[g_selServer];
    if (g_selChannel >= (int)srv.channels.size()) g_selChannel = 0;
    Channel& chan = srv.channels[g_selChannel];

    BeginPanel("Servers", ImVec2(0, 0), ImVec2(wServers, H), ImVec4(0.12f, 0.12f, 0.14f, 1));
    if (ImGui::IsWindowFocused()) g_focusedPanel = 0;
    ImGui::TextDisabled("SERVERS");
    ImGui::Separator();
    for (int i = 0; i < (int)g_servers.size(); ++i) {
        ImGui::PushID(i);
        if (ImGui::Selectable(g_servers[i].name.c_str(), g_selServer == i, 0, ImVec2(0, 56))) {
            g_selServer = i;
            g_selChannel = 0;
            g_scrollBottom = true;
            g_focusRequest = "Channels";
        }
        ImGui::PopID();
    }
    EndPanel();

    BeginPanel("Channels", ImVec2(wServers, 0), ImVec2(wChannels, H), ImVec4(0.17f, 0.18f, 0.19f, 1));
    if (ImGui::IsWindowFocused()) g_focusedPanel = 1;
    ImGui::Text("%s", srv.name.c_str());
    ImGui::Separator();
    ImGui::TextDisabled("TEXT CHANNELS");
    for (int i = 0; i < (int)srv.channels.size(); ++i) {
        ImGui::PushID(i);
        std::string label = "# " + srv.channels[i].name;
        if (ImGui::Selectable(label.c_str(), g_selChannel == i, 0, ImVec2(0, 48))) {
            g_selChannel = i;
            g_scrollBottom = true;
            g_focusRequest = "Chat";
        }
        ImGui::PopID();
    }
    EndPanel();

    BeginPanel("Chat", ImVec2(wServers + wChannels, 0), ImVec2(wChat, H), ImVec4(0.19f, 0.20f, 0.22f, 1));
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_ChildWindows)) g_focusedPanel = 2;
    ImGui::Text("# %s", chan.name.c_str());
    ImGui::Separator();

    const ImGuiStyle& st = ImGui::GetStyle();
    const float footer = ImGui::GetFrameHeight() + st.ItemSpacing.y + st.WindowPadding.y;
    ImGui::BeginChild("##messages", ImVec2(0, -footer), false);
    for (int i = 0; i < (int)chan.messages.size(); ++i) {
        const Message& m = chan.messages[i];
        ImGui::PushID(i);
        ImGui::PushStyleColor(ImGuiCol_Text, m.color);
        std::string head = m.author + "   " + m.time;
        ImGui::Selectable(head.c_str(), false);
        ImGui::PopStyleColor();
        ImGui::TextWrapped("%s", m.text.c_str());
        ImGui::PopID();
    }
    if (g_scrollBottom) {
        ImGui::SetScrollHereY(1.0f);
        g_scrollBottom = false;
    }
    ImGui::EndChild();

    std::string hint = "Message #" + chan.name;
    ImGui::SetNextItemWidth(-190.0f);
    bool enter = ImGui::InputTextWithHint("##input", hint.c_str(), g_input, sizeof(g_input),
                                          ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    bool clicked = ImGui::Button("Send", ImVec2(170, 0));
    if (enter || clicked) {
        std::string text = g_input[0] ? g_input : "(test) Hello from PS4!";
        chan.messages.push_back({"You", "now", text, ImVec4(0.9f, 0.9f, 0.4f, 1)});
        LOGI("Sent dummy message in #%s: %s", chan.name.c_str(), text.c_str());
        g_input[0] = '\0';
        g_scrollBottom = true;
    }
    EndPanel();
}

static void CrashHandler(int sig) {
    LOGE("Caught signal %d - crashing", sig);
    dlog::close();
    std::_Exit(1);
}

static void OpenAllControllers() {
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            SDL_GameController* gc = SDL_GameControllerOpen(i);
            LOGI("Controller %d: %s", i, gc ? SDL_GameControllerName(gc) : "open failed");
        }
    }
}

int main(int, char**) {
    dlog::open();
    LOGI("=== discord_ps4 starting (log: %s) ===", dlog::filePath());
    std::signal(SIGSEGV, CrashHandler);
    std::signal(SIGABRT, CrashHandler);

    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        LOGE("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }
    LOGI("SDL_Init ok");

    SDL_Window* window = SDL_CreateWindow("discord_ps4", SDL_WINDOWPOS_UNDEFINED,
                                          SDL_WINDOWPOS_UNDEFINED, SCREEN_W, SCREEN_H,
                                          SDL_WINDOW_SHOWN);
    if (!window) {
        LOGE("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        LOGE("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    LOGI("Window + software renderer created (%dx%d)", SCREEN_W, SCREEN_H);

    OpenAllControllers();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    io.FontGlobalScale = 1.6f;
    ApplyDiscordStyle();

    ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer2_Init(renderer);
    LOGI("ImGui initialised");

    BuildDummyData();

    bool running = true;
    unsigned long frame = 0;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            ImGui_ImplSDL2_ProcessEvent(&ev);
            if (ev.type == SDL_QUIT) running = false;
            if (ev.type == SDL_CONTROLLERDEVICEADDED) {
                SDL_GameController* gc = SDL_GameControllerOpen(ev.cdevice.which);
                LOGI("Controller added: %s", gc ? SDL_GameControllerName(gc) : "open failed");
            }
            if (ev.type == SDL_CONTROLLERDEVICEREMOVED) LOGI("Controller removed");
        }

        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        DrawUI();
        ImGui::Render();

        SDL_SetRenderDrawColor(renderer, 31, 32, 36, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);

        if (++frame == 1) LOGI("First frame presented");
        SDL_Delay(16);
    }

    LOGI("Shutting down");
    ImGui_ImplSDLRenderer2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    dlog::close();
    return 0;
}
