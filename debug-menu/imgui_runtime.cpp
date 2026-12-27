#include "imgui_runtime.h"

#include "imgui.h"
#include "backends/imgui_impl_dx9.h"
#include "backends/imgui_impl_win32.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND window, UINT message,
                                                             WPARAM wParam, LPARAM lParam);

namespace {

bool g_initialized = false;

void ApplyStyle() {
    ImGuiStyle& style = ImGui::GetStyle();
    ImGui::StyleColorsDark(&style);
    style.WindowRounding = 8.0f;
    style.ChildRounding = 6.0f;
    style.FrameRounding = 5.0f;
    style.PopupRounding = 5.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding = 4.0f;
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.WindowPadding = ImVec2(14.0f, 12.0f);
    style.FramePadding = ImVec2(8.0f, 5.0f);
    style.ItemSpacing = ImVec2(8.0f, 7.0f);

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.025f, 0.045f, 0.080f, 0.97f);
    colors[ImGuiCol_ChildBg] = ImVec4(0.035f, 0.065f, 0.110f, 0.88f);
    colors[ImGuiCol_Border] = ImVec4(0.12f, 0.43f, 0.64f, 0.70f);
    colors[ImGuiCol_FrameBg] = ImVec4(0.055f, 0.105f, 0.165f, 1.00f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.08f, 0.26f, 0.38f, 1.00f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.08f, 0.34f, 0.50f, 1.00f);
    colors[ImGuiCol_TitleBg] = ImVec4(0.025f, 0.075f, 0.125f, 1.00f);
    colors[ImGuiCol_TitleBgActive] = ImVec4(0.035f, 0.18f, 0.29f, 1.00f);
    colors[ImGuiCol_CheckMark] = ImVec4(0.24f, 0.82f, 1.00f, 1.00f);
    colors[ImGuiCol_SliderGrab] = ImVec4(0.20f, 0.70f, 0.95f, 1.00f);
    colors[ImGuiCol_SliderGrabActive] = ImVec4(0.32f, 0.88f, 1.00f, 1.00f);
    colors[ImGuiCol_Button] = ImVec4(0.07f, 0.25f, 0.37f, 1.00f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.08f, 0.40f, 0.58f, 1.00f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.06f, 0.52f, 0.72f, 1.00f);
    colors[ImGuiCol_Header] = ImVec4(0.06f, 0.25f, 0.38f, 1.00f);
    colors[ImGuiCol_HeaderHovered] = ImVec4(0.08f, 0.40f, 0.58f, 1.00f);
    colors[ImGuiCol_HeaderActive] = ImVec4(0.06f, 0.52f, 0.72f, 1.00f);
    colors[ImGuiCol_Tab] = ImVec4(0.035f, 0.13f, 0.21f, 1.00f);
    colors[ImGuiCol_TabHovered] = ImVec4(0.08f, 0.40f, 0.58f, 1.00f);
    colors[ImGuiCol_TabSelected] = ImVec4(0.06f, 0.31f, 0.46f, 1.00f);
    colors[ImGuiCol_TableHeaderBg] = ImVec4(0.04f, 0.17f, 0.27f, 1.00f);
}

}  // namespace

namespace fofui {

bool Initialize(HWND window, IDirect3DDevice9* device) {
    if (g_initialized) return true;
    if (!window || !device) return false;
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    ApplyStyle();
    if (!ImGui_ImplWin32_Init(window)) {
        ImGui::DestroyContext();
        return false;
    }
    if (!ImGui_ImplDX9_Init(device)) {
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        return false;
    }
    g_initialized = true;
    return true;
}

void Shutdown() {
    if (!g_initialized) return;
    ImGui_ImplDX9_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    g_initialized = false;
}

void BeforeDeviceReset() {
    if (g_initialized) ImGui_ImplDX9_InvalidateDeviceObjects();
}

void AfterDeviceReset(HRESULT resetResult) {
    if (g_initialized && SUCCEEDED(resetResult)) ImGui_ImplDX9_CreateDeviceObjects();
}

bool BeginFrame() {
    if (!g_initialized) return false;
    ImGui_ImplDX9_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    return true;
}

void RenderFrame() {
    if (!g_initialized) return;
    ImGui::Render();
    ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
}

bool HandleWindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    return g_initialized && ImGui_ImplWin32_WndProcHandler(window, message, wParam, lParam) != 0;
}

bool WantsKeyboard() {
    return g_initialized && ImGui::GetIO().WantCaptureKeyboard;
}

bool WantsMouse() {
    return g_initialized && ImGui::GetIO().WantCaptureMouse;
}

}  // namespace fofui
