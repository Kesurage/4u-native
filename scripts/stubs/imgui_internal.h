// The offline whole-tree syntax check's imgui_internal stub: the ImGuiWindow surface +
// the internal helpers settings_panel.cpp uses. (The real build has the vendored one.)
#pragma once
#include "imgui.h"

template <typename T> static inline T ImMin(T a, T b) { return a < b ? a : b; }
template <typename T> static inline T ImMax(T a, T b) { return a >= b ? a : b; }
template <typename T> static inline T ImClamp(T v, T mn, T mx) { return v < mn ? mn : (v > mx ? mx : v); }
static inline float ImSaturate(float f) { return f < 0 ? 0 : (f > 1 ? 1 : f); }
static inline int ImFloorInt(float f) { return (int)f; }

// (the real imgui_internal.h's own surface the tree touches)
namespace ImGui {
    void PushItemFlag(int, bool);
    void PopItemFlag();
    void PushMultiItemsWidths(int, float);
    void SetScrollY(ImGuiWindow*, float);
}

// The window: the fields settings_panel.cpp reads through w-> / the panel's own helpers.
struct ImGuiWindow {
    ImVec2 Pos;
    ImVec2 Size;
    ImVec2 ContentSize;
    ImVec2 ContentSizeExplicit;
    ImVec2 ContentSizeRect;
    ImVec2 Scroll;
    ImVec2 ScrollMax;
    ImVec2 ScrollTarget;
    ImVec2 ScrollTargetEdgeDir;
    bool ScrollbarX = false, ScrollbarY = false;
    bool SkipItems = false;
    int ID = 0;
    ImGuiID NavLastId = 0;
    const char* Name = 0;
    float WindowBorderSize = 0;
    float FontDpiScale = 1;
    ImRect InnerClipRect;
    ImRect OuterRectClipped;
    ImRect InnerRect;
    ImRect WorkRect;
    ImRect ClipRect;
    struct ImDrawList* DrawList = 0;
    unsigned int GetID(const char*);
    unsigned int GetIDNoKeepAlive(const char*);
    ImGuiID GetIDStatic(const char*);
    ImRect MenubarRect() const { return ImRect(); }
    ImRect Rect() const { return ImRect(Pos, ImVec2(Pos.x + Size.x, Pos.y + Size.y)); }
};
