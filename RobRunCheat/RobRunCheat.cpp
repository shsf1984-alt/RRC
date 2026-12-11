// language: C++, file: RobRunCheat.cpp
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dwmapi.h>
#include <tlhelp32.h>
#include <thread>
#include <atomic>
#include <cstdio>
#include <vector>
#include <string>
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include "memory.hpp"
#include "math.hpp"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwmapi.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

Memory mem;
uintptr_t game_asm = 0;
uintptr_t game_class_rva = 0x820C1A0;

bool menu_open = true;
bool esp_enabled = true;

// Отладочные переменные
uintptr_t dbg_class_ptr = 0;
uintptr_t dbg_game_model = 0;
uintptr_t dbg_battle_model = 0;
uintptr_t dbg_world_entities = 0;
uintptr_t dbg_dict = 0;
int dbg_count = 0;
const char* dbg_path = "None";

struct PlayerData {
    SDK::Vector3 pos = { 0.0f, 0.0f, 0.0f };
};
std::vector<PlayerData> render_players;
SDK::BattleCameraModel current_cam;

ID3D11Device* g_pd3dDevice = nullptr;
ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
IDXGISwapChain* g_pSwapChain = nullptr;
ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;
HWND g_hwnd = nullptr;

void UpdateOverlayPosition() {
    HWND game_hwnd = FindWindowW(nullptr, L"Rob Run");
    if (!game_hwnd) game_hwnd = FindWindowW(nullptr, L"ROB RUN");
    if (game_hwnd) {
        RECT r; GetClientRect(game_hwnd, &r);
        POINT tl = { r.left, r.top }; ClientToScreen(game_hwnd, &tl);
        SetWindowPos(g_hwnd, HWND_TOPMOST, tl.x, tl.y, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProc(hWnd, msg, wParam, lParam);
}

bool CreateDeviceD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd; ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2; sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1; sd.Windowed = TRUE; sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    if (D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext) != S_OK) return false;
    ID3D11Texture2D* pBackBuffer = nullptr;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    if (pBackBuffer) { g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView); pBackBuffer->Release(); }
    return true;
}

void CleanupDeviceD3D() {
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CheatThread() {
    while (true) {
        if (mem.pid == 0) {
            DWORD pid = 0;
            HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
            PROCESSENTRY32W pe{ sizeof(pe) };
            if (Process32FirstW(snap, &pe)) do {
                if (_wcsicmp(pe.szExeFile, L"ROB RUN.exe") == 0) { pid = pe.th32ProcessID; break; }
            } while (Process32NextW(snap, &pe));
            CloseHandle(snap);
            if (pid) { if (mem.init(pid)) { game_asm = mem.get_base(L"GameAssembly.dll"); } }
            Sleep(1000); continue;
        }

        if (game_asm && game_class_rva != 0) {
            render_players.clear();
            dbg_count = 0;
            dbg_path = "None";

            dbg_class_ptr = mem.read<uintptr_t>(game_asm + game_class_rva);

            if (dbg_class_ptr > 0x10000) {
                uintptr_t possible_models[4];

                possible_models[0] = dbg_class_ptr;
                possible_models[1] = mem.read<uintptr_t>(dbg_class_ptr + 0xD8);
                possible_models[2] = mem.read<uintptr_t>(dbg_class_ptr + 0x78);
                uintptr_t static_fields = mem.read<uintptr_t>(dbg_class_ptr + 0xB8);
                possible_models[3] = static_fields > 0x10000 ? mem.read<uintptr_t>(static_fields) : 0;

                for (int i = 0; i < 4; i++) {
                    uintptr_t model = possible_models[i];
                    if (model < 0x10000 || model > 0x7FFFFFFFFFFF) continue;

                    uintptr_t battle = mem.read<uintptr_t>(model + 0x10);
                    if (battle < 0x10000 || battle > 0x7FFFFFFFFFFF) continue;

                    uintptr_t world = mem.read<uintptr_t>(battle + 0x518);
                    if (world < 0x10000 || world > 0x7FFFFFFFFFFF) continue;

                    uintptr_t dict = mem.read<uintptr_t>(world + 0x18);
                    if (dict < 0x10000 || dict > 0x7FFFFFFFFFFF) continue;

                    int count = mem.read<int>(dict + 0x20);
                    if (count > 0 && count < 500) {
                        dbg_game_model = model;
                        dbg_battle_model = battle;
                        dbg_world_entities = world;
                        dbg_dict = dict;
                        dbg_count = count;

                        if (i == 0) dbg_path = "GameClass";
                        if (i == 1) dbg_path = "GameClass + 0xD8";
                        if (i == 2) dbg_path = "GameClass + 0x78";
                        if (i == 3) dbg_path = "static_fields";

                        uintptr_t cam_ptr = mem.read<uintptr_t>(battle + 0x358);
                        if (cam_ptr > 0x10000) current_cam = mem.read<SDK::BattleCameraModel>(cam_ptr + 0x10);

                        uintptr_t entries = mem.read<uintptr_t>(dict + 0x18);
                        if (entries) {
                            for (int j = 0; j < count; j++) {
                                uintptr_t char_model = mem.read<uintptr_t>(entries + (j * 0x18) + 0x10);
                                if (!char_model) continue;

                                PlayerData p;
                                uintptr_t transform = mem.read<uintptr_t>(char_model + 0x58);
                                if (!transform) continue;

                                SDK::CharacterTransformModel t = mem.read<SDK::CharacterTransformModel>(transform + 0x10);
                                p.pos = { t.X, t.Y, t.Z };

                                if (p.pos.x != 0.0f && p.pos.y != 0.0f) {
                                    render_players.push_back(p);
                                }
                            }
                        }
                        break;
                    }
                }
            }
        }
        Sleep(16);
    }
}

void Render() {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(600, 400), ImGuiCond_Always);

    if (menu_open) {
        ImGui::Begin("Rob Run Cheat", &menu_open);
        ImGui::Checkbox("ESP Enabled", &esp_enabled);
        ImGui::Text("Status: %s", mem.pid ? "Attached" : "Waiting");
        ImGui::Text("Entities found: %d", (int)render_players.size());
        ImGui::Separator();
        ImGui::Text("DEBUG CHAIN:");
        ImGui::Text("Path: %s", dbg_path);
        ImGui::Text("GameModel: 0x%llX", dbg_game_model);
        ImGui::Text("BattleModel: 0x%llX", dbg_battle_model);
        ImGui::Text("Dict: 0x%llX | Count: %d", dbg_dict, dbg_count);
        ImGui::End();
    }

    if (esp_enabled && mem.pid) {
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        RECT rect; GetClientRect(g_hwnd, &rect);
        int w = rect.right - rect.left; int h = rect.bottom - rect.top;

        for (const auto& p : render_players) {
            // Временная тестовая отрисовка в центре экрана
            dl->AddRect(ImVec2(w / 2 - 25, h / 2 - 50), ImVec2(w / 2 + 25, h / 2 + 50), IM_COL32(0, 255, 0, 255), 0.0f, 0, 1.5f);
            dl->AddText(ImVec2(w / 2 - 25, h / 2 - 65), IM_COL32(255, 255, 255, 255), "TARGET FOUND");
        }
    }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int) {
    AllocConsole();
    FILE* fDummy;
    freopen_s(&fDummy, "CONOUT$", "w", stdout);
    freopen_s(&fDummy, "CONOUT$", "w", stderr);

    WNDCLASSEX wc{ sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW; wc.lpfnWndProc = WndProc; wc.hInstance = hInstance; wc.lpszClassName = L"CheatOverlay";
    RegisterClassEx(&wc);
    g_hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOOLWINDOW, L"CheatOverlay", L"", WS_POPUP, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), nullptr, nullptr, hInstance, nullptr);
    SetLayeredWindowAttributes(g_hwnd, RGB(0, 0, 0), 0, LWA_COLORKEY);
    MARGINS margins = { -1, -1, -1, -1 }; DwmExtendFrameIntoClientArea(g_hwnd, &margins);
    ShowWindow(g_hwnd, SW_SHOW); UpdateWindow(g_hwnd);

    if (!CreateDeviceD3D(g_hwnd)) { CleanupDeviceD3D(); return 1; }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.FontGlobalScale = 1.2f;

    ImGui::StyleColorsDark();
    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    std::thread(CheatThread).detach();

    bool done = false;
    while (!done) {
        MSG msg; while (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessage(&msg); if (msg.message == WM_QUIT) done = true; }
        if (done) break;
        UpdateOverlayPosition();
        LONG_PTR exStyle = GetWindowLongPtr(g_hwnd, GWL_EXSTYLE);
        if (io.WantCaptureMouse) exStyle &= ~WS_EX_TRANSPARENT; else exStyle |= WS_EX_TRANSPARENT;
        SetWindowLongPtr(g_hwnd, GWL_EXSTYLE, exStyle);
        if (GetAsyncKeyState(VK_INSERT) & 1) menu_open = !menu_open;

        ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame();
        Render();
        ImGui::Render();
        const float clear_color_with_alpha[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_pSwapChain->Present(1, 0);
    }
    ImGui_ImplDX11_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext();
    CleanupDeviceD3D(); DestroyWindow(g_hwnd);
    return 0;
}