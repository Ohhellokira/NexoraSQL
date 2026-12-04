#pragma once
#include "imgui.h"

namespace UI {
    constexpr float kTitleBarHeight = 36.0f;
    constexpr float kRadius = 8.0f;

    constexpr float kHoverSpeed = 15.0f;
    constexpr float kSlideSpeed = 18.0f;
    constexpr float kPopupOpenSpeed = 10.0f;
    constexpr float kThemeTransitionSpeed = 6.0f;
    constexpr float kContentFadeSpeed = 10.0f;

    constexpr float kSecondaryFontScale = 0.85f;

    struct ThemeSpec {
        const char* name;
        ImVec4 bgDeep, bgWindow, bgPanel, bgInput, bgHover;
        ImVec4 accent, accentHover, accentActive;
        ImVec4 textPrimary, textMuted;
        ImVec4 success, error, errorFill, highlight;
    };

    int ThemeCount();
    const ThemeSpec& GetThemeSpec(int index);
    int GetThemeIndex();
    void SetThemeIndex(int index, bool animate = true);
    void TickThemeTransition();

    namespace Color {
        ImVec4 BgDeep();
        ImVec4 BgWindow();
        ImVec4 BgPanel();
        ImVec4 BgInput();
        ImVec4 BgHover();
        ImVec4 Accent();
        ImVec4 AccentHover();
        ImVec4 AccentActive();
        ImVec4 TextPrimary();
        ImVec4 TextMuted();
        ImVec4 Success();
        ImVec4 Error();
        ImVec4 ErrorFill();
        ImVec4 Highlight();
        ImVec4 BorderSubtle();
    }

    void ApplyTheme();
    void SetBoldFont(ImFont* font);
    ImVec4 TitleBarColor(bool focused);
    void DrawPanelChrome(ImVec2 pos, ImVec2 size);

    float Animate(ImGuiID id, float target, float speed = kHoverSpeed);
    inline float AnimateHover(ImGuiID id, bool hovered, float speed = kHoverSpeed) { return Animate(id, hovered ? 1.0f : 0.0f, speed); }
    void ResetAnim(ImGuiID id, float value = 0.0f);

    void PushSecondaryFont();
    inline void PopSecondaryFont() { ImGui::PopFont(); }

    void DrawFocusRingIfActive();

    enum class IconKind { None, Database, Search, Play, Table, View, ListHeader, Terminal, ArrowLeft, UploadDrop, Refresh, Gear, History, Close, Trash, Pin, PinFilled };

    void DrawIcon(IconKind kind, ImDrawList* dl, ImVec2 center, float size, ImU32 color, float thickness = 1.5f);
    void DrawSpinner(ImDrawList* dl, ImVec2 center, float radius, ImU32 color, float thickness = 2.0f);
    void DrawDashedRect(ImVec2 mn, ImVec2 mx, ImU32 col, float thickness = 1.5f, float dash = 7.0f, float gap = 6.0f);

    enum class ButtonVariant { Secondary, Primary, Success };

    bool Button(const char* label, const ImVec2& size = ImVec2(0, 0), ButtonVariant variant = ButtonVariant::Secondary,
                IconKind icon = IconKind::None);

    void PanelHeaderTitle(const char* text, IconKind icon = IconKind::None);
    void PanelHeaderDivider();

    bool Toggle(const char* label, bool* value);

    bool SelectableAnimated(const char* label, bool selected, const ImVec2& size = ImVec2(0, 0),
                             IconKind icon = IconKind::None);

    bool IconInputTextWithHint(IconKind icon, const char* strId, const char* hint, char* buf, size_t bufSize,
                                ImGuiInputTextFlags flags = 0);
}
