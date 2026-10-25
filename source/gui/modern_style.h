// modern_style.h - VISUAL-1 (2026-10-24): the standalone's controls around the panel in a calm, current dark style
// (rounded fields, a graphite background, the panel's blue as the accent) and a proper UI typeface from the OS
// instead of ImGui's bitmap font. Only looks: no widget changes.
#pragma once
#include "imgui.h"
#include <filesystem>

namespace Ms2kStyle {

inline ImVec4 rgb(int r, int g, int b, float a = 1.0f) { return ImVec4(r / 255.0f, g / 255.0f, b / 255.0f, a); }

inline void apply()
{
    ImGui::StyleColorsDark();
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowPadding = ImVec2(14, 10);
    s.FramePadding = ImVec2(10, 5);
    s.ItemSpacing = ImVec2(10, 7);
    s.ItemInnerSpacing = ImVec2(7, 5);
    s.WindowRounding = 0.0f;
    s.FrameRounding = 6.0f;
    s.PopupRounding = 8.0f;
    s.GrabRounding = 6.0f;
    s.ScrollbarRounding = 8.0f;
    s.TabRounding = 6.0f;
    s.WindowBorderSize = 0.0f;
    s.FrameBorderSize = 1.0f;
    s.PopupBorderSize = 1.0f;
    s.GrabMinSize = 12.0f;

    ImVec4* c = s.Colors;
    const ImVec4 accent = rgb(74, 146, 214), accentHi = rgb(104, 170, 232), accentLo = rgb(52, 112, 172);
    c[ImGuiCol_Text]                 = rgb(226, 231, 236);
    c[ImGuiCol_TextDisabled]         = rgb(128, 140, 152);
    c[ImGuiCol_WindowBg]             = rgb(19, 22, 26);
    c[ImGuiCol_ChildBg]              = rgb(19, 22, 26);
    c[ImGuiCol_PopupBg]              = rgb(28, 32, 38, 0.98f);
    c[ImGuiCol_Border]               = rgb(255, 255, 255, 0.07f);
    c[ImGuiCol_FrameBg]              = rgb(32, 37, 44);
    c[ImGuiCol_FrameBgHovered]       = rgb(40, 47, 56);
    c[ImGuiCol_FrameBgActive]        = rgb(46, 55, 66);
    c[ImGuiCol_Button]               = rgb(38, 44, 52);
    c[ImGuiCol_ButtonHovered]        = rgb(50, 59, 70);
    c[ImGuiCol_ButtonActive]         = accentLo;
    c[ImGuiCol_Header]               = rgb(44, 52, 62);
    c[ImGuiCol_HeaderHovered]        = accentLo;
    c[ImGuiCol_HeaderActive]         = accent;
    c[ImGuiCol_CheckMark]            = accentHi;
    c[ImGuiCol_SliderGrab]           = accent;
    c[ImGuiCol_SliderGrabActive]     = accentHi;
    c[ImGuiCol_Separator]            = rgb(255, 255, 255, 0.08f);
    c[ImGuiCol_ScrollbarBg]          = rgb(19, 22, 26);
    c[ImGuiCol_ScrollbarGrab]        = rgb(52, 60, 70);
    c[ImGuiCol_ScrollbarGrabHovered] = rgb(64, 74, 86);
    c[ImGuiCol_ScrollbarGrabActive]  = accentLo;
    c[ImGuiCol_TitleBg]              = rgb(19, 22, 26);
    c[ImGuiCol_TitleBgActive]        = rgb(24, 28, 33);
}

// The UI typeface: the system's sans (macOS Helvetica Neue, Windows Segoe UI), else ImGui's own font.
inline ImFont* loadUiFont(float px = 15.0f)
{
    ImGuiIO& io = ImGui::GetIO();
    for (const char* p : {
#ifdef _WIN32
             "C:\\Windows\\Fonts\\segoeui.ttf", "C:\\Windows\\Fonts\\arial.ttf",
#else
             "/System/Library/Fonts/HelveticaNeue.ttc", "/System/Library/Fonts/Supplemental/Arial.ttf",
             "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
#endif
         }) {
        std::error_code ec;
        if (std::filesystem::exists(p, ec)) if (ImFont* f = io.Fonts->AddFontFromFileTTF(p, px)) return f;
    }
    return io.Fonts->AddFontDefault();
}

} // namespace Ms2kStyle
