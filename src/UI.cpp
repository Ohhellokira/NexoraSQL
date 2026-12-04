#define IMGUI_DEFINE_MATH_OPERATORS
#include "UI.h"
#include "imgui_internal.h"
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <vector>

namespace {
    std::unordered_map<ImGuiID, float> g_anim;
    ImFont* g_boldFont = nullptr;

    void dashedLine(ImDrawList* dl, ImVec2 p1, ImVec2 p2, ImU32 col, float thickness, float dash, float gap) {
        ImVec2 delta(p2.x - p1.x, p2.y - p1.y);
        float len = std::sqrt(delta.x * delta.x + delta.y * delta.y);
        if (len < 0.5f) return;
        ImVec2 dir(delta.x / len, delta.y / len);
        float pos = 0.0f;
        bool draw = true;
        while (pos < len) {
            float segLen = std::min(draw ? dash : gap, len - pos);
            if (draw) {
                ImVec2 a(p1.x + dir.x * pos, p1.y + dir.y * pos);
                ImVec2 b(p1.x + dir.x * (pos + segLen), p1.y + dir.y * (pos + segLen));
                dl->AddLine(a, b, col, thickness);
            }
            pos += segLen;
            draw = !draw;
        }
    }
}

void UI::SetBoldFont(ImFont* font) { g_boldFont = font; }

float UI::Animate(ImGuiID id, float target, float speed) {
    float& v = g_anim[id];
    float dt = ImGui::GetIO().DeltaTime;
    float t = std::min(1.0f, dt * speed);
    v = v + (target - v) * t;
    if (std::fabs(v - target) < 0.001f) v = target;
    return v;
}

void UI::ResetAnim(ImGuiID id, float value) { g_anim[id] = value; }

namespace {
    ImVec4 HSV(float h, float s, float v, float a = 1.0f) {
        float r, g, b;
        ImGui::ColorConvertHSVtoRGB(h, s, v, r, g, b);
        return ImVec4(r, g, b, a);
    }

    UI::ThemeSpec MakeDark(const char* name, float bgHue, float bgSat, float accentHue, float accentSat) {
        UI::ThemeSpec t{};
        t.name = name;
        t.bgDeep    = HSV(bgHue, bgSat, 0.055f);
        t.bgWindow  = HSV(bgHue, bgSat, 0.110f);
        t.bgPanel   = HSV(bgHue, bgSat, 0.175f);
        t.bgInput   = HSV(bgHue, bgSat, 0.250f);
        t.bgHover   = HSV(bgHue, bgSat, 0.320f);
        t.accent       = HSV(accentHue, accentSat, 0.92f);
        t.accentHover  = HSV(accentHue, accentSat * 0.80f, 0.97f);
        t.accentActive = HSV(accentHue, accentSat, 0.68f);
        t.textPrimary = HSV(bgHue, bgSat * 0.18f, 0.93f);
        t.textMuted   = HSV(bgHue, bgSat * 0.22f, 0.64f);
        t.success   = HSV(130.0f / 360.0f, 0.50f, 0.82f);
        t.error     = HSV(350.0f / 360.0f, 0.58f, 0.88f);
        t.errorFill = HSV(350.0f / 360.0f, 0.55f, 0.52f);
        t.highlight = HSV(46.0f / 360.0f, 0.65f, 0.93f);
        return t;
    }

    UI::ThemeSpec MakeLight(const char* name, float bgHue, float bgSat, float accentHue, float accentSat) {
        UI::ThemeSpec t{};
        t.name = name;
        t.bgDeep    = HSV(bgHue, bgSat, 0.74f);
        t.bgWindow  = HSV(bgHue, bgSat * 0.55f, 0.965f);
        t.bgPanel   = HSV(bgHue, bgSat * 0.45f, 0.915f);
        t.bgInput   = HSV(bgHue, bgSat * 0.38f, 0.865f);
        t.bgHover   = HSV(bgHue, bgSat * 0.38f, 0.800f);
        t.accent       = HSV(accentHue, accentSat, 0.52f);
        t.accentHover  = HSV(accentHue, accentSat, 0.62f);
        t.accentActive = HSV(accentHue, accentSat, 0.40f);
        t.textPrimary = HSV(bgHue, bgSat * 0.35f, 0.14f);
        t.textMuted   = HSV(bgHue, bgSat * 0.30f, 0.40f);
        t.success   = HSV(130.0f / 360.0f, 0.55f, 0.38f);
        t.error     = HSV(350.0f / 360.0f, 0.62f, 0.46f);
        t.errorFill = HSV(350.0f / 360.0f, 0.55f, 0.52f);
        t.highlight = HSV(42.0f / 360.0f, 0.75f, 0.50f);
        return t;
    }

    UI::ThemeSpec MakeAmoled(const char* name, float accentHue, float accentSat) {
        UI::ThemeSpec t{};
        t.name = name;
        t.bgDeep   = ImVec4(0.0f, 0.0f, 0.0f, 1.0f);
        t.bgWindow = ImVec4(0.0f, 0.0f, 0.0f, 1.0f);
        t.bgPanel  = HSV(accentHue, accentSat * 0.30f, 0.085f);
        t.bgInput  = HSV(accentHue, accentSat * 0.30f, 0.155f);
        t.bgHover  = HSV(accentHue, accentSat * 0.30f, 0.225f);
        t.accent       = HSV(accentHue, accentSat, 0.92f);
        t.accentHover  = HSV(accentHue, accentSat * 0.80f, 0.97f);
        t.accentActive = HSV(accentHue, accentSat, 0.68f);
        t.textPrimary = ImVec4(0.92f, 0.93f, 0.95f, 1.0f);
        t.textMuted   = ImVec4(0.55f, 0.57f, 0.62f, 1.0f);
        t.success   = HSV(130.0f / 360.0f, 0.50f, 0.82f);
        t.error     = HSV(350.0f / 360.0f, 0.58f, 0.88f);
        t.errorFill = HSV(350.0f / 360.0f, 0.55f, 0.52f);
        t.highlight = HSV(46.0f / 360.0f, 0.65f, 0.93f);
        return t;
    }

    enum class Mode { Dark, Light, Amoled };
    struct Seed { const char* name; Mode mode; float bgHue, bgSat, accentHue, accentSat; };
    const Seed kSeeds[] = {
        { "Catppuccin Mocha", Mode::Dark, 240,0.17f, 267,0.55f },
        { "Dracula",          Mode::Dark, 235,0.16f, 291,0.55f },
        { "Nord",             Mode::Dark, 220,0.14f, 193,0.40f },
        { "Gruvbox Dark",     Mode::Dark,  28,0.28f,  24,0.65f },
        { "One Dark",         Mode::Dark, 220,0.13f, 207,0.55f },
        { "Monokai",          Mode::Dark,  60,0.10f, 326,0.60f },
        { "Tokyo Night",      Mode::Dark, 231,0.24f, 261,0.55f },
        { "Rose Pine",        Mode::Dark, 260,0.18f, 343,0.42f },
        { "Night Owl",        Mode::Dark, 220,0.32f, 180,0.50f },
        { "Ayu Dark",         Mode::Dark, 200,0.18f,  35,0.78f },
        { "Horizon",          Mode::Dark, 345,0.18f, 350,0.62f },
        { "Palenight",        Mode::Dark, 250,0.20f, 270,0.48f },
        { "Cobalt2",          Mode::Dark, 206,0.58f,  50,0.80f },
        { "Synthwave",        Mode::Dark, 266,0.38f, 320,0.82f },
        { "Oceanic",          Mode::Dark, 196,0.28f, 175,0.50f },
        { "Everforest Dark",  Mode::Dark,  95,0.14f, 100,0.35f },
        { "Zenburn",          Mode::Dark,  70,0.10f,  70,0.32f },
        { "Material Darker",  Mode::Dark,   0,0.00f, 174,0.55f },
        { "GitHub Dark",      Mode::Dark, 215,0.20f, 212,0.60f },
        { "VS Code Dark+",    Mode::Dark, 220,0.14f, 207,0.65f },
        { "Vesper",           Mode::Dark,  32,0.07f,  45,0.72f },
        { "Panda",            Mode::Dark, 230,0.26f, 325,0.50f },
        { "Winter Is Coming", Mode::Dark, 210,0.32f, 195,0.55f },
        { "Cyberpunk Neon",   Mode::Dark, 280,0.42f, 320,0.88f },
        { "Catppuccin Latte", Mode::Light, 220,0.30f, 266,0.50f },
        { "Solarized Light",  Mode::Light,  45,0.35f, 205,0.60f },
        { "GitHub Light",     Mode::Light, 210,0.10f, 212,0.60f },
        { "One Light",        Mode::Light, 220,0.10f, 207,0.55f },
        { "Gruvbox Light",    Mode::Light,  40,0.32f,  20,0.60f },
        { "Everforest Light", Mode::Light,  85,0.22f, 100,0.35f },
        { "Rose Pine Dawn",   Mode::Light,  30,0.26f, 343,0.42f },
        { "Paper",            Mode::Light,  45,0.09f,  25,0.50f },
        { "Ayu Light",        Mode::Light,  45,0.26f,  35,0.72f },
        { "Atom Light",       Mode::Light, 210,0.09f, 207,0.55f },
        { "Spring Bloom",     Mode::Light, 330,0.22f, 340,0.50f },
        { "Mint Fresh",       Mode::Light, 160,0.22f, 165,0.50f },
        { "Monochrome Dark",  Mode::Dark,    0,0.00f,   0,0.00f },
        { "High Contrast",    Mode::Dark,    0,0.00f,  50,0.92f },
        { "Sandstone",        Mode::Light,  35,0.26f,  15,0.55f },
        { "Deep Space",       Mode::Dark,  250,0.46f, 280,0.62f },
        { "AMOLED Purple",    Mode::Amoled,  0,0.00f, 267,0.55f },
        { "AMOLED Blue",      Mode::Amoled,  0,0.00f, 207,0.65f },
        { "AMOLED Green",     Mode::Amoled,  0,0.00f, 140,0.55f },
        { "AMOLED Red",       Mode::Amoled,  0,0.00f, 350,0.65f },
        { "AMOLED Amber",     Mode::Amoled,  0,0.00f,  40,0.80f },
        { "AMOLED Mono",      Mode::Amoled,  0,0.00f,   0,0.00f },
        { "AMOLED High Contrast", Mode::Amoled, 0,0.00f, 50,0.92f },
    };
    const int kThemeCount = (int)(sizeof(kSeeds) / sizeof(kSeeds[0]));

    std::vector<UI::ThemeSpec> BuildThemes() {
        std::vector<UI::ThemeSpec> out;
        out.reserve(kThemeCount);
        for (auto& s : kSeeds) {
            float bh = s.bgHue / 360.0f, ah = s.accentHue / 360.0f;
            switch (s.mode) {
            case Mode::Light:  out.push_back(MakeLight(s.name, bh, s.bgSat, ah, s.accentSat)); break;
            case Mode::Amoled: out.push_back(MakeAmoled(s.name, ah, s.accentSat)); break;
            case Mode::Dark:
            default:           out.push_back(MakeDark(s.name, bh, s.bgSat, ah, s.accentSat)); break;
            }
        }
        return out;
    }

    const std::vector<UI::ThemeSpec>& Themes() {
        static std::vector<UI::ThemeSpec> themes = BuildThemes();
        return themes;
    }

    int g_themeIndex = 0;
    int g_prevThemeIndex = 0;
    float g_themeTransitionT = 1.0f;

    ImVec4 Blend(ImVec4 from, ImVec4 to) {
        return g_themeTransitionT >= 1.0f ? to : ImLerp(from, to, g_themeTransitionT);
    }
}

int UI::ThemeCount() { return (int)Themes().size(); }
const UI::ThemeSpec& UI::GetThemeSpec(int index) { return Themes()[index]; }
int UI::GetThemeIndex() { return g_themeIndex; }

static void ApplyThemeColorsToStyle();

void UI::SetThemeIndex(int index, bool animate) {
    if (index < 0 || index >= ThemeCount() || index == g_themeIndex) return;
    g_prevThemeIndex = animate ? g_themeIndex : index;
    g_themeIndex = index;
    g_themeTransitionT = animate ? 0.0f : 1.0f;
    ApplyThemeColorsToStyle();
}

void UI::TickThemeTransition() {
    if (g_themeTransitionT >= 1.0f) return;
    g_themeTransitionT = std::min(1.0f, g_themeTransitionT + ImGui::GetIO().DeltaTime * kThemeTransitionSpeed);
    ApplyThemeColorsToStyle();
}

ImVec4 UI::Color::BgDeep()       { return Blend(GetThemeSpec(g_prevThemeIndex).bgDeep, GetThemeSpec(g_themeIndex).bgDeep); }
ImVec4 UI::Color::BgWindow()     { return Blend(GetThemeSpec(g_prevThemeIndex).bgWindow, GetThemeSpec(g_themeIndex).bgWindow); }
ImVec4 UI::Color::BgPanel()      { return Blend(GetThemeSpec(g_prevThemeIndex).bgPanel, GetThemeSpec(g_themeIndex).bgPanel); }
ImVec4 UI::Color::BgInput()      { return Blend(GetThemeSpec(g_prevThemeIndex).bgInput, GetThemeSpec(g_themeIndex).bgInput); }
ImVec4 UI::Color::BgHover()      { return Blend(GetThemeSpec(g_prevThemeIndex).bgHover, GetThemeSpec(g_themeIndex).bgHover); }
ImVec4 UI::Color::Accent()       { return Blend(GetThemeSpec(g_prevThemeIndex).accent, GetThemeSpec(g_themeIndex).accent); }
ImVec4 UI::Color::AccentHover()  { return Blend(GetThemeSpec(g_prevThemeIndex).accentHover, GetThemeSpec(g_themeIndex).accentHover); }
ImVec4 UI::Color::AccentActive() { return Blend(GetThemeSpec(g_prevThemeIndex).accentActive, GetThemeSpec(g_themeIndex).accentActive); }
ImVec4 UI::Color::TextPrimary()  { return Blend(GetThemeSpec(g_prevThemeIndex).textPrimary, GetThemeSpec(g_themeIndex).textPrimary); }
ImVec4 UI::Color::TextMuted()    { return Blend(GetThemeSpec(g_prevThemeIndex).textMuted, GetThemeSpec(g_themeIndex).textMuted); }
ImVec4 UI::Color::Success()      { return Blend(GetThemeSpec(g_prevThemeIndex).success, GetThemeSpec(g_themeIndex).success); }
ImVec4 UI::Color::Error()        { return Blend(GetThemeSpec(g_prevThemeIndex).error, GetThemeSpec(g_themeIndex).error); }
ImVec4 UI::Color::ErrorFill()    { return Blend(GetThemeSpec(g_prevThemeIndex).errorFill, GetThemeSpec(g_themeIndex).errorFill); }
ImVec4 UI::Color::Highlight()    { return Blend(GetThemeSpec(g_prevThemeIndex).highlight, GetThemeSpec(g_themeIndex).highlight); }
ImVec4 UI::Color::BorderSubtle() { return ImVec4(1.000f, 1.000f, 1.000f, 0.085f); }

ImVec4 UI::TitleBarColor(bool focused) {
    ImVec4 base = Color::BgWindow();
    if (focused) return base;
    return ImVec4(base.x * 0.88f, base.y * 0.88f, base.z * 0.88f, base.w);
}

void UI::ApplyTheme() {
    ImGuiStyle& style = ImGui::GetStyle();
    ImGui::StyleColorsDark();

    style.WindowRounding = kRadius;
    style.ChildRounding = kRadius;
    style.FrameRounding = kRadius;
    style.PopupRounding = kRadius;
    style.GrabRounding = kRadius;
    style.ScrollbarRounding = kRadius;
    style.TabRounding = kRadius;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 0.0f;
    style.FrameBorderSize = 0.0f;
    style.PopupBorderSize = 1.0f;
    style.ScrollbarSize = 12.0f;
    style.IndentSpacing = 16.0f;
    style.FramePadding = ImVec2(8, 4);
    style.ItemSpacing = ImVec2(8, 6);
    style.ItemInnerSpacing = ImVec2(4, 4);

    ApplyThemeColorsToStyle();
}

static void ApplyThemeColorsToStyle() {
    using namespace UI;
    ImGuiStyle& style = ImGui::GetStyle();

    ImVec4* c = style.Colors;
    ImVec4 bgDeep = Color::BgDeep(), bgWindow = Color::BgWindow(), bgPanel = Color::BgPanel();
    ImVec4 bgInput = Color::BgInput(), bgHover = Color::BgHover();
    ImVec4 accent = Color::Accent(), accentHover = Color::AccentHover(), accentActive = Color::AccentActive();

    c[ImGuiCol_Text]                = Color::TextPrimary();
    c[ImGuiCol_TextDisabled]        = Color::TextMuted();
    c[ImGuiCol_WindowBg]            = bgWindow;
    c[ImGuiCol_ChildBg]             = bgPanel;
    c[ImGuiCol_PopupBg]             = bgPanel;
    c[ImGuiCol_Border]              = ImVec4(bgDeep.x, bgDeep.y, bgDeep.z, 0.50f);
    c[ImGuiCol_BorderShadow]        = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg]             = bgInput;
    c[ImGuiCol_FrameBgHovered]      = bgHover;
    c[ImGuiCol_FrameBgActive]       = bgHover;
    c[ImGuiCol_TitleBg]             = bgDeep;
    c[ImGuiCol_TitleBgActive]       = bgDeep;
    c[ImGuiCol_TitleBgCollapsed]    = bgDeep;
    c[ImGuiCol_MenuBarBg]           = bgPanel;
    c[ImGuiCol_ScrollbarBg]         = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab]       = ImVec4(1, 1, 1, 0.12f);
    c[ImGuiCol_ScrollbarGrabHovered]= ImVec4(1, 1, 1, 0.20f);
    c[ImGuiCol_ScrollbarGrabActive] = ImVec4(1, 1, 1, 0.28f);
    c[ImGuiCol_CheckMark]           = accent;
    c[ImGuiCol_SliderGrab]          = accent;
    c[ImGuiCol_SliderGrabActive]    = accentHover;
    c[ImGuiCol_Button]              = ImVec4(1, 1, 1, 0.00f);
    c[ImGuiCol_ButtonHovered]       = ImVec4(1, 1, 1, 0.08f);
    c[ImGuiCol_ButtonActive]        = ImVec4(1, 1, 1, 0.13f);
    c[ImGuiCol_Header]              = ImVec4(accent.x, accent.y, accent.z, 0.40f);
    c[ImGuiCol_HeaderHovered]       = ImVec4(accentHover.x, accentHover.y, accentHover.z, 0.55f);
    c[ImGuiCol_HeaderActive]        = ImVec4(accentActive.x, accentActive.y, accentActive.z, 0.80f);
    c[ImGuiCol_Separator]           = ImVec4(bgDeep.x, bgDeep.y, bgDeep.z, 0.60f);
    c[ImGuiCol_SeparatorHovered]    = accent;
    c[ImGuiCol_SeparatorActive]     = accentHover;
    c[ImGuiCol_ResizeGrip]          = ImVec4(1, 1, 1, 0.06f);
    c[ImGuiCol_ResizeGripHovered]   = ImVec4(1, 1, 1, 0.14f);
    c[ImGuiCol_ResizeGripActive]    = ImVec4(1, 1, 1, 0.20f);
    c[ImGuiCol_Tab]                 = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_TabHovered]          = ImVec4(1, 1, 1, 0.08f);
    c[ImGuiCol_TabSelected]         = ImVec4(1, 1, 1, 0.10f);
    c[ImGuiCol_TabSelectedOverline] = accent;
    c[ImGuiCol_TableHeaderBg]       = bgInput;
    c[ImGuiCol_TableBorderLight]    = ImVec4(bgDeep.x, bgDeep.y, bgDeep.z, 0.70f);
    c[ImGuiCol_TableBorderStrong]   = ImVec4(bgDeep.x, bgDeep.y, bgDeep.z, 0.90f);
    c[ImGuiCol_TableRowBg]          = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_TableRowBgAlt]       = ImVec4(1, 1, 1, 0.02f);
    c[ImGuiCol_TextSelectedBg]      = ImVec4(accent.x, accent.y, accent.z, 0.35f);
    c[ImGuiCol_NavCursor]           = accent;
    c[ImGuiCol_DragDropTarget]      = accentHover;
    c[ImGuiCol_ModalWindowDimBg]    = ImVec4(0.0f, 0.0f, 0.0f, 0.45f);
}

void UI::DrawIcon(IconKind kind, ImDrawList* dl, ImVec2 c, float size, ImU32 color, float thickness) {
    float r = size * 0.5f;
    switch (kind) {
    case IconKind::Database: {
        float rx = r * 0.85f, ry = r * 0.26f;
        for (int i = -1; i <= 1; i++)
            dl->AddEllipse(ImVec2(c.x, c.y + i * ry * 1.7f), ImVec2(rx, ry), color, 0.0f, 0, thickness);
        break;
    }
    case IconKind::Search: {
        float lensR = r * 0.55f;
        ImVec2 lensC(c.x - r * 0.15f, c.y - r * 0.15f);
        dl->AddCircle(lensC, lensR, color, 0, thickness);
        ImVec2 dir(0.7071f, 0.7071f);
        ImVec2 handleStart(lensC.x + dir.x * lensR, lensC.y + dir.y * lensR);
        ImVec2 handleEnd(c.x + r * 0.9f, c.y + r * 0.9f);
        dl->AddLine(handleStart, handleEnd, color, thickness + 0.4f);
        break;
    }
    case IconKind::Play: {
        float w = r * 0.9f;
        ImVec2 p1(c.x - w * 0.5f, c.y - w * 0.75f);
        ImVec2 p2(c.x - w * 0.5f, c.y + w * 0.75f);
        ImVec2 p3(c.x + w * 0.75f, c.y);
        dl->AddTriangleFilled(p1, p2, p3, color);
        break;
    }
    case IconKind::Table: {
        ImVec2 mn(c.x - r * 0.85f, c.y - r * 0.85f), mx(c.x + r * 0.85f, c.y + r * 0.85f);
        dl->AddRect(mn, mx, color, 2.0f, 0, thickness);
        dl->AddLine(ImVec2(mn.x, c.y), ImVec2(mx.x, c.y), color, thickness);
        dl->AddLine(ImVec2(c.x, mn.y), ImVec2(c.x, mx.y), color, thickness);
        break;
    }
    case IconKind::View: {
        dl->AddEllipse(c, ImVec2(r * 0.9f, r * 0.55f), color, 0.0f, 0, thickness);
        dl->AddCircleFilled(c, r * 0.22f, color);
        break;
    }
    case IconKind::ListHeader: {
        float x0 = c.x - r * 0.9f;
        float ys[3] = { c.y - r * 0.6f, c.y, c.y + r * 0.6f };
        float ws[3] = { r * 1.6f, r * 1.2f, r * 1.4f };
        for (int i = 0; i < 3; i++)
            dl->AddLine(ImVec2(x0, ys[i]), ImVec2(x0 + ws[i], ys[i]), color, thickness);
        break;
    }
    case IconKind::Terminal: {
        float x0 = c.x - r * 0.85f;
        dl->AddLine(ImVec2(x0, c.y - r * 0.4f), ImVec2(x0 + r * 0.55f, c.y), color, thickness);
        dl->AddLine(ImVec2(x0 + r * 0.55f, c.y), ImVec2(x0, c.y + r * 0.4f), color, thickness);
        dl->AddLine(ImVec2(c.x + r * 0.05f, c.y + r * 0.5f), ImVec2(c.x + r * 0.85f, c.y + r * 0.5f), color, thickness);
        break;
    }
    case IconKind::ArrowLeft: {
        float x0 = c.x - r * 0.85f, x1 = c.x + r * 0.85f;
        dl->AddLine(ImVec2(x0, c.y), ImVec2(x1, c.y), color, thickness);
        dl->AddLine(ImVec2(x0, c.y), ImVec2(x0 + r * 0.55f, c.y - r * 0.5f), color, thickness);
        dl->AddLine(ImVec2(x0, c.y), ImVec2(x0 + r * 0.55f, c.y + r * 0.5f), color, thickness);
        break;
    }
    case IconKind::UploadDrop: {
        float shaftTop = c.y - r * 0.8f, shaftBottom = c.y + r * 0.05f;
        dl->AddLine(ImVec2(c.x, shaftTop), ImVec2(c.x, shaftBottom), color, thickness);
        dl->AddTriangleFilled(ImVec2(c.x - r * 0.35f, shaftBottom - r * 0.05f),
                               ImVec2(c.x + r * 0.35f, shaftBottom - r * 0.05f),
                               ImVec2(c.x, shaftBottom + r * 0.35f), color);
        float trayY = c.y + r * 0.75f;
        dl->AddLine(ImVec2(c.x - r * 0.9f, trayY), ImVec2(c.x + r * 0.9f, trayY), color, thickness);
        dl->AddLine(ImVec2(c.x - r * 0.9f, trayY), ImVec2(c.x - r * 0.9f, trayY - r * 0.35f), color, thickness);
        dl->AddLine(ImVec2(c.x + r * 0.9f, trayY), ImVec2(c.x + r * 0.9f, trayY - r * 0.35f), color, thickness);
        break;
    }
    case IconKind::Refresh: {
        float ringR = r * 0.78f;
        float startAngle = -0.35f;
        float endAngle = startAngle + 6.2831853f * 0.82f;
        dl->PathArcTo(c, ringR, startAngle, endAngle, 20);
        dl->PathStroke(color, thickness);
        ImVec2 tip(c.x + ringR * std::cos(endAngle), c.y + ringR * std::sin(endAngle));
        ImVec2 tangent(-std::sin(endAngle), std::cos(endAngle));
        ImVec2 normal(std::cos(endAngle), std::sin(endAngle));
        float headLen = r * 0.34f;
        ImVec2 back(tip.x - tangent.x * headLen * 0.6f, tip.y - tangent.y * headLen * 0.6f);
        ImVec2 p1(back.x + normal.x * headLen * 0.5f, back.y + normal.y * headLen * 0.5f);
        ImVec2 p2(back.x - normal.x * headLen * 0.5f, back.y - normal.y * headLen * 0.5f);
        dl->AddTriangleFilled(tip, p1, p2, color);
        dl->AddLine(c, ImVec2(c.x, c.y - r * 0.36f), color, thickness);
        dl->AddLine(c, ImVec2(c.x + r * 0.24f, c.y + r * 0.20f), color, thickness);
        break;
    }
    case IconKind::Gear: {
        float ringR = r * 0.52f;
        dl->AddCircle(c, ringR, color, 0, thickness);
        const int teeth = 8;
        for (int i = 0; i < teeth; i++) {
            float ang = (6.2831853f / teeth) * (float)i;
            ImVec2 dir(std::cos(ang), std::sin(ang));
            ImVec2 p1(c.x + dir.x * ringR, c.y + dir.y * ringR);
            ImVec2 p2(c.x + dir.x * (ringR + r * 0.24f), c.y + dir.y * (ringR + r * 0.24f));
            dl->AddLine(p1, p2, color, thickness + 0.3f);
        }
        dl->AddCircleFilled(c, ringR * 0.38f, color);
        break;
    }
    case IconKind::History: {
        float ringR = r * 0.74f;
        dl->AddCircle(c, ringR, color, 0, thickness);
        dl->AddLine(c, ImVec2(c.x, c.y - ringR * 0.55f), color, thickness);
        dl->AddLine(c, ImVec2(c.x + ringR * 0.4f, c.y + ringR * 0.12f), color, thickness);
        break;
    }
    case IconKind::Close: {
        float s = r * 0.5f;
        dl->AddLine(ImVec2(c.x - s, c.y - s), ImVec2(c.x + s, c.y + s), color, thickness);
        dl->AddLine(ImVec2(c.x - s, c.y + s), ImVec2(c.x + s, c.y - s), color, thickness);
        break;
    }
    case IconKind::Trash: {
        float w = r * 0.85f, h = r * 0.95f;
        ImVec2 topLeft(c.x - w * 0.5f, c.y - h * 0.3f);
        ImVec2 bottomRight(c.x + w * 0.5f, c.y + h * 0.65f);
        dl->AddRect(topLeft, bottomRight, color, 1.0f, 0, thickness);
        dl->AddLine(ImVec2(c.x - w * 0.7f, c.y - h * 0.3f), ImVec2(c.x + w * 0.7f, c.y - h * 0.3f), color, thickness);
        dl->AddLine(ImVec2(c.x - w * 0.22f, c.y - h * 0.48f), ImVec2(c.x + w * 0.22f, c.y - h * 0.48f), color, thickness);
        break;
    }
    case IconKind::Pin:
    case IconKind::PinFilled: {
        ImVec2 head(c.x, c.y - r * 0.35f);
        float headR = r * 0.42f;
        if (kind == IconKind::PinFilled)
            dl->AddCircleFilled(head, headR, color, 16);
        dl->AddCircle(head, headR, color, 16, thickness);
        float collarY = head.y + headR + 1.0f;
        dl->AddLine(ImVec2(c.x - r * 0.55f, collarY), ImVec2(c.x + r * 0.55f, collarY), color, thickness);
        dl->AddLine(ImVec2(c.x, collarY), ImVec2(c.x, c.y + r), color, thickness);
        break;
    }
    case IconKind::None:
    default:
        break;
    }
}

void UI::DrawSpinner(ImDrawList* dl, ImVec2 center, float radius, ImU32 color, float thickness) {
    float spin = (float)ImGui::GetTime() * 6.0f;
    float start = spin;
    float end = start + 6.2831853f * 0.75f;
    dl->PathArcTo(center, radius, start, end, 24);
    dl->PathStroke(color, thickness);
}

void UI::PushSecondaryFont() {
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * kSecondaryFontScale);
}

void UI::DrawFocusRingIfActive() {
    if (!ImGui::IsItemActive()) return;
    ImVec2 mn = ImGui::GetItemRectMin(), mx = ImGui::GetItemRectMax();
    ImGui::GetWindowDrawList()->AddRect(mn, mx, ImGui::GetColorU32(Color::Accent()), ImGui::GetStyle().FrameRounding, 0, 1.5f);
}

void UI::DrawPanelChrome(ImVec2 pos, ImVec2 size) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float r = ImGui::GetStyle().ChildRounding;
    ImVec2 mn = pos, mx = ImVec2(pos.x + size.x, pos.y + size.y);

    for (int i = 3; i >= 1; i--) {
        float off = (float)i * 1.6f;
        ImU32 col = ImGui::GetColorU32(ImVec4(0, 0, 0, 0.05f));
        dl->AddRectFilled(ImVec2(mn.x - off * 0.25f, mn.y + off * 0.5f), ImVec2(mx.x + off * 0.25f, mx.y + off),
                           col, r + off * 0.5f);
    }
    dl->AddRect(mn, mx, ImGui::GetColorU32(Color::BorderSubtle()), r, 0, 1.0f);
}

void UI::DrawDashedRect(ImVec2 mn, ImVec2 mx, ImU32 col, float thickness, float dash, float gap) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dashedLine(dl, ImVec2(mn.x, mn.y), ImVec2(mx.x, mn.y), col, thickness, dash, gap);
    dashedLine(dl, ImVec2(mx.x, mn.y), ImVec2(mx.x, mx.y), col, thickness, dash, gap);
    dashedLine(dl, ImVec2(mx.x, mx.y), ImVec2(mn.x, mx.y), col, thickness, dash, gap);
    dashedLine(dl, ImVec2(mn.x, mx.y), ImVec2(mn.x, mn.y), col, thickness, dash, gap);
}

bool UI::Button(const char* label, const ImVec2& sizeArg, ButtonVariant variant, IconKind icon) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    ImGuiStyle& style = ImGui::GetStyle();
    const char* labelEnd = ImGui::FindRenderedTextEnd(label);
    ImVec2 labelSize = ImGui::CalcTextSize(label, labelEnd);

    float iconSize = labelSize.y;
    float iconGap = (icon != IconKind::None && labelSize.x > 0.0f) ? style.ItemInnerSpacing.x + 2.0f : 0.0f;
    float contentWidth = (icon != IconKind::None ? iconSize + iconGap : 0.0f) + labelSize.x;

    ImVec2 pos = window->DC.CursorPos;
    ImVec2 size = ImGui::CalcItemSize(sizeArg, contentWidth + style.FramePadding.x * 2.0f,
                                       labelSize.y + style.FramePadding.y * 2.0f);
    ImRect bb(pos, pos + size);

    ImGui::ItemSize(size, style.FramePadding.y);
    ImGuiID id = window->GetID(label);
    if (!ImGui::ItemAdd(bb, id)) return false;

    bool hovered, held;
    bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);

    float hoverAmt = AnimateHover(id, hovered || held);
    ImDrawList* dl = window->DrawList;
    float rounding = style.FrameRounding;

    ImVec4 restFill, hoverFill, pressFill, textColor;
    bool permanentShadow = (variant != ButtonVariant::Secondary);
    bool drawBorder = (variant == ButtonVariant::Secondary);
    switch (variant) {
    case ButtonVariant::Primary: {
        ImVec4 a = Color::Accent(), ah = Color::AccentHover(), aa = Color::AccentActive();
        restFill = a; hoverFill = ah; pressFill = aa;
        textColor = ImVec4(1, 1, 1, 1);
        break;
    }
    case ButtonVariant::Success: {
        ImVec4 s = Color::Success();
        restFill = ImVec4(s.x * 0.50f, s.y * 0.50f, s.z * 0.50f, 1.0f);
        hoverFill = ImVec4(s.x * 0.60f, s.y * 0.60f, s.z * 0.60f, 1.0f);
        pressFill = ImVec4(s.x * 0.42f, s.y * 0.42f, s.z * 0.42f, 1.0f);
        textColor = ImVec4(1, 1, 1, 1);
        break;
    }
    case ButtonVariant::Secondary:
    default:
        restFill = ImVec4(1, 1, 1, 0.05f);
        hoverFill = ImVec4(1, 1, 1, 0.11f);
        pressFill = ImVec4(1, 1, 1, 0.16f);
        textColor = Color::TextPrimary();
        break;
    }

    if (permanentShadow || hoverAmt > 0.02f) {
        float alpha = (permanentShadow ? 0.20f : 0.0f) + 0.16f * hoverAmt;
        ImU32 shadow = ImGui::GetColorU32(ImVec4(0, 0, 0, alpha));
        dl->AddRectFilled(ImVec2(bb.Min.x, bb.Min.y + 2), ImVec2(bb.Max.x, bb.Max.y + 3), shadow, rounding + 2.0f);
    }

    ImVec4 fill = ImLerp(restFill, held ? pressFill : hoverFill, hoverAmt);
    if (fill.w > 0.003f)
        dl->AddRectFilled(bb.Min, bb.Max, ImGui::GetColorU32(fill), rounding);
    if (drawBorder) {
        ImVec4 borderCol = ImLerp(Color::BorderSubtle(), ImVec4(1, 1, 1, 0.30f), hoverAmt);
        dl->AddRect(bb.Min, bb.Max, ImGui::GetColorU32(borderCol), rounding, 0, 1.0f);
    }

    ImFont* textFont = permanentShadow && g_boldFont ? g_boldFont : ImGui::GetFont();
    ImU32 textCol = ImGui::GetColorU32(textColor);
    float contentStartX = bb.Min.x + (size.x - contentWidth) * 0.5f;
    if (icon != IconKind::None) {
        ImVec2 iconCenter(contentStartX + iconSize * 0.5f, bb.Min.y + size.y * 0.5f);
        DrawIcon(icon, dl, iconCenter, iconSize, textCol);
        contentStartX += iconSize + iconGap;
    }
    ImVec2 textPos(contentStartX, bb.Min.y + (size.y - labelSize.y) * 0.5f);
    if (textFont == g_boldFont)
        dl->AddText(textFont, ImGui::GetFontSize(), textPos, textCol, label, labelEnd);
    else
        dl->AddText(textPos, textCol, label, labelEnd);

    return pressed;
}

void UI::PanelHeaderTitle(const char* text, IconKind icon) {
    ImGuiStyle& style = ImGui::GetStyle();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImFont* font = g_boldFont ? g_boldFont : ImGui::GetFont();
    float fontSize = ImGui::GetFontSize() * 1.15f;
    ImVec2 textSize = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, text);
    float iconSize = fontSize * 0.85f;
    float gap = (icon != IconKind::None) ? style.ItemInnerSpacing.x + 2.0f : 0.0f;
    float rowHeight = std::max(textSize.y, iconSize);
    float totalWidth = (icon != IconKind::None ? iconSize + gap : 0.0f) + textSize.x;

    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImU32 col = ImGui::GetColorU32(Color::TextPrimary());
    float textX = pos.x;
    if (icon != IconKind::None) {
        ImVec2 iconCenter(pos.x + iconSize * 0.5f, pos.y + rowHeight * 0.5f);
        DrawIcon(icon, dl, iconCenter, iconSize, col);
        textX += iconSize + gap;
    }
    ImVec2 textPos(textX, pos.y + (rowHeight - textSize.y) * 0.5f);
    dl->AddText(font, fontSize, textPos, col, text);
    if (!g_boldFont)
        dl->AddText(font, fontSize, ImVec2(textPos.x + 0.7f, textPos.y), col, text);

    ImGui::Dummy(ImVec2(totalWidth, rowHeight));
}

void UI::PanelHeaderDivider() {
    ImVec2 pos = ImGui::GetCursorScreenPos();
    float width = ImGui::GetContentRegionAvail().x;
    ImGui::GetWindowDrawList()->AddLine(pos, ImVec2(pos.x + width, pos.y), ImGui::GetColorU32(ImGuiCol_Separator), 1.0f);
    ImGui::Dummy(ImVec2(0, 1));
}

bool UI::Toggle(const char* label, bool* v) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    ImGuiStyle& style = ImGui::GetStyle();
    const char* labelEnd = ImGui::FindRenderedTextEnd(label);
    ImVec2 labelSize = ImGui::CalcTextSize(label, labelEnd);

    float frameH = ImGui::GetFrameHeight();
    float height = frameH * 0.85f;
    float width = height * 1.8f;
    ImVec2 pos = window->DC.CursorPos;
    float trackY = pos.y + (frameH - height) * 0.5f;
    ImRect trackBb(ImVec2(pos.x, trackY), ImVec2(pos.x + width, trackY + height));
    float labelGap = labelSize.x > 0.0f ? style.ItemInnerSpacing.x + labelSize.x : 0.0f;
    ImRect totalBb(pos, ImVec2(pos.x + width + labelGap, pos.y + frameH));

    ImGui::ItemSize(totalBb.GetSize(), style.FramePadding.y);
    ImGuiID id = window->GetID(label);
    if (!ImGui::ItemAdd(totalBb, id)) return false;

    bool hovered, held;
    bool pressed = ImGui::ButtonBehavior(totalBb, id, &hovered, &held);
    if (pressed) *v = !*v;

    float hoverAmt = AnimateHover(id, hovered);
    float onAmt = Animate(id ^ 0x5bd1e995u, *v ? 1.0f : 0.0f, kSlideSpeed);

    ImDrawList* dl = window->DrawList;
    ImVec4 offCol = style.Colors[ImGuiCol_FrameBg];
    ImVec4 onCol = style.Colors[ImGuiCol_CheckMark];
    ImVec4 trackCol = ImLerp(offCol, onCol, onAmt);
    trackCol = ImLerp(trackCol, ImVec4(trackCol.x + 0.06f, trackCol.y + 0.06f, trackCol.z + 0.06f, trackCol.w), hoverAmt);
    dl->AddRectFilled(trackBb.Min, trackBb.Max, ImGui::GetColorU32(trackCol), height * 0.5f);

    float thumbR = height * 0.5f - 2.0f;
    float thumbX = ImLerp(trackBb.Min.x + height * 0.5f, trackBb.Max.x - height * 0.5f, onAmt);
    float thumbY = trackBb.Min.y + height * 0.5f;
    dl->AddCircleFilled(ImVec2(thumbX, thumbY), thumbR, IM_COL32(255, 255, 255, 235), 16);

    if (labelSize.x > 0.0f) {
        ImVec2 textPos(trackBb.Max.x + style.ItemInnerSpacing.x, pos.y + (frameH - labelSize.y) * 0.5f);
        dl->AddText(textPos, ImGui::GetColorU32(ImGuiCol_Text), label, labelEnd);
    }
    return pressed;
}

bool UI::SelectableAnimated(const char* label, bool selected, const ImVec2& sizeArg, IconKind icon) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    ImGuiStyle& style = ImGui::GetStyle();
    const char* labelEnd = ImGui::FindRenderedTextEnd(label);

    const char* nl = nullptr;
    for (const char* p = label; p < labelEnd; ++p) { if (*p == '\n') { nl = p; break; } }

    ImVec2 titleSize = ImGui::CalcTextSize(label, nl ? nl : labelEnd);
    float subFontSize = ImGui::GetStyle().FontSizeBase * kSecondaryFontScale;
    const float subGap = 2.0f;
    ImVec2 subSize(0, 0);
    ImFont* font = ImGui::GetFont();
    if (nl)
        subSize = font->CalcTextSizeA(subFontSize, FLT_MAX, 0.0f, nl + 1, labelEnd);
    ImVec2 labelSize(ImMax(titleSize.x, subSize.x), titleSize.y + (nl ? subGap + subSize.y : 0.0f));

    ImVec2 pos = window->DC.CursorPos;
    ImVec2 size = ImGui::CalcItemSize(sizeArg, ImGui::GetContentRegionAvail().x,
                                       labelSize.y + style.FramePadding.y * 2.0f);
    ImRect bb(pos, pos + size);

    ImGui::ItemSize(size, style.FramePadding.y);
    ImGuiID id = window->GetID(label);
    if (!ImGui::ItemAdd(bb, id)) return false;

    bool hovered, held;
    bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);

    float hoverAmt = AnimateHover(id, hovered || held);
    ImVec4 base = selected ? style.Colors[ImGuiCol_Header] : ImVec4(0, 0, 0, 0);
    ImVec4 hoverTarget = selected ? style.Colors[ImGuiCol_HeaderActive] : style.Colors[ImGuiCol_HeaderHovered];
    ImVec4 fill = ImLerp(base, hoverTarget, hoverAmt);

    ImDrawList* dl = window->DrawList;
    if (fill.w > 0.003f)
        dl->AddRectFilled(bb.Min, bb.Max, ImGui::GetColorU32(fill), style.FrameRounding);

    float textIndent = 0.0f;
    if (icon != IconKind::None) {
        float iconSize = 18.0f;
        ImVec2 iconCenter(bb.Min.x + style.FramePadding.x + iconSize * 0.5f, (bb.Min.y + bb.Max.y) * 0.5f);
        DrawIcon(icon, dl, iconCenter, iconSize, ImGui::GetColorU32(ImGuiCol_Text));
        textIndent = iconSize + style.ItemInnerSpacing.x + 2.0f;
    }
    ImVec2 textPos(bb.Min.x + style.FramePadding.x + textIndent, bb.Min.y + style.FramePadding.y);
    float availRight = bb.Max.x - style.FramePadding.x;
    bool titleFits = titleSize.x <= (availRight - textPos.x);
    bool subFits = !nl || subSize.x <= (availRight - textPos.x);
    dl->PushClipRect(bb.Min, bb.Max, true);
    ImGui::RenderTextEllipsis(dl, textPos, ImVec2(availRight, textPos.y + titleSize.y), availRight,
                               label, nl ? nl : labelEnd, &titleSize);
    if (nl) {
        ImVec2 subPos(textPos.x, textPos.y + titleSize.y + subGap);
        ImGui::PushFont(nullptr, subFontSize);
        ImGui::PushStyleColor(ImGuiCol_Text, Color::TextMuted());
        ImGui::RenderTextEllipsis(dl, subPos, ImVec2(availRight, subPos.y + subSize.y), availRight,
                                   nl + 1, labelEnd, &subSize);
        ImGui::PopStyleColor();
        ImGui::PopFont();
    }
    dl->PopClipRect();

    if (hovered && (!titleFits || !subFits)) {
        ImGui::BeginTooltip();
        ImGui::TextUnformatted(label, labelEnd);
        ImGui::EndTooltip();
    }

    return pressed;
}

bool UI::IconInputTextWithHint(IconKind icon, const char* strId, const char* hint, char* buf, size_t bufSize,
                                ImGuiInputTextFlags flags) {
    ImGuiStyle& style = ImGui::GetStyle();
    float iconSize = ImGui::GetFontSize() * 0.85f;
    float extraLeft = iconSize + style.ItemInnerSpacing.x;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(style.FramePadding.x + extraLeft, style.FramePadding.y));
    bool changed = ImGui::InputTextWithHint(strId, hint, buf, bufSize, flags);
    ImVec2 rectMin = ImGui::GetItemRectMin();
    ImVec2 rectMax = ImGui::GetItemRectMax();
    bool active = ImGui::IsItemActive();
    ImGui::PopStyleVar();

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 iconCenter(rectMin.x + style.FramePadding.x + iconSize * 0.5f, (rectMin.y + rectMax.y) * 0.5f);
    DrawIcon(icon, dl, iconCenter, iconSize, ImGui::GetColorU32(Color::TextMuted()));
    if (active)
        dl->AddRect(rectMin, rectMax, ImGui::GetColorU32(Color::Accent()), ImGui::GetStyle().FrameRounding, 0, 1.5f);
    return changed;
}
