#pragma once
#include <cstdint>
#include <cstddef>
typedef int ImDrawFlags;
struct ImGuiWindow;
#define ImDrawFlags_Closed 1
#define ImDrawFlags_RoundCornersAll 2
#define ImDrawFlags_RoundCornersNone 4
#define IM_ARRAYSIZE(_ARR) ((int)(sizeof(_ARR) / sizeof(*(_ARR))))
// a syntax-check stub of Dear ImGui for the sandbox: the panel includes <imgui.h> for its
// types; the real build has the vendored one. Only what settings_panel.cpp references.
typedef uint32_t ImU32;
typedef unsigned int ImGuiID;
typedef void* ImTextureID;
#define IM_PI 3.14159265358979323846f
#define IM_COL32_A_MASK 0xFF000000
#define IM_COL32(R,G,B,A) (((ImU32)(A)<<24)|((ImU32)(B)<<16)|((ImU32)(G)<<8)|(ImU32)(R))
struct ImVec2 { float x = 0, y = 0; ImVec2() {} ImVec2(float a, float b) : x(a), y(b) {} };
struct ImVec4 { float x = 0, y = 0, z = 0, w = 0; ImVec4() {} ImVec4(float a, float b, float c, float d) : x(a), y(b), z(c), w(d) {} };
struct ImFont {
    // (the vendored imgui's real signature: imgui.h:3963)
    ImVec2 CalcTextSizeA(float, float, float, const char*, const char* = 0, const char** = 0);
    const char* CalcWordWrapPosA(float, const char*, const char*, float);
    float FontSize = 14.0f;
};
enum ImGuiCol_ { ImGuiCol_WindowBg = 0, ImGuiCol_Text = 1, ImGuiCol_COUNT = 2 };
enum ImGuiDir_ { ImGuiDir_None = -1, ImGuiDir_Left = 0, ImGuiDir_Right = 1, ImGuiDir_Up = 2, ImGuiDir_Down = 3 };
enum ImGuiWindowFlags_ { ImGuiWindowFlags_None = 0 };
enum ImGuiSliderFlags_ { ImGuiSliderFlags_None = 0 };
enum ImGuiInputTextFlags_ { ImGuiInputTextFlags_None = 0 };
typedef int ImGuiWindowFlags; typedef int ImGuiCol; typedef int ImGuiDir;
typedef int ImGuiSliderFlags; typedef int ImGuiInputTextFlags;
template <typename T> struct ImVector { int Size = 0; int Capacity = 0; T* Data = nullptr; T& operator[](int i) { return Data[i]; } };
struct ImFontAtlas { ImFont* AddFontFromFileTTF(const char*, float); ImVector<ImFont*> Fonts; ImFont* GetFontAtIndex(int); };
struct ImGuiIO { ImFont* FontDefault = nullptr; float FontGlobalScale = 1; float FontSize = 1; bool FontAllowUserScaling = false; ImFontAtlas* Fonts = nullptr; };
struct ImDrawList {
    void AddRectFilled(const ImVec2&, const ImVec2&, ImU32, float rounding = 0);
    void AddCircleFilled(const ImVec2&, float, ImU32, int n = 12);
    void AddCircle(const ImVec2&, float, ImU32, int n = 12, float t = 1);
    void AddBezierCubic(const ImVec2&, const ImVec2&, const ImVec2&, const ImVec2&, ImU32, float);
    void AddLine(const ImVec2&, const ImVec2&, ImU32, float t = 1);
    void AddRect(const ImVec2&, const ImVec2&, ImU32, float rounding = 0, float t = 1);
    void AddTriangleFilled(const ImVec2&, const ImVec2&, const ImVec2&, ImU32);
    void AddText(const ImVec2&, ImU32, const char*);
    void AddText(ImFont*, float, const ImVec2&, ImU32, const char*, const char* = 0, float = 0.0f, const ImVec4* = 0);
    void AddConvexPolyFilled(const ImVec2*, int, ImU32);
    void PathLineTo(const ImVec2&);
    void PathStroke(ImU32, int flags = 0, float thickness = 1);
    void PathArcToFast(const ImVec2&, float, int, int, int);
    void PathClear();
    void PathFillConcave(ImU32);
    void PathEllipticalArcTo(const ImVec2&, const ImVec2&, float, float, float, int = 0, float = 0);
    void AddEllipseFilled(const ImVec2&, const ImVec2&, ImU32, int = 0, float = 0);
    void AddEllipse(const ImVec2&, const ImVec2&, ImU32, int = 0, float = 0, float = 1);
    void PushClipRectFullScreen(const ImVec2& = ImVec2(), float = 0, ImU32 = 0, int = 0);
    void PushClipRect(const ImVec2&, const ImVec2&, bool);
    void PopClipRect(void);
    void AddPolyline(const ImVec2*, int, ImU32, int, float);
    void AddQuadFilled(const ImVec2&, const ImVec2&, const ImVec2&, const ImVec2&, ImU32);
    void PathArcTo(const ImVec2&, float, float, float, int = 10);
    void AddImage(ImTextureID, const ImVec2&, const ImVec2&, const ImVec2& = ImVec2(), const ImVec2& = ImVec2(), ImU32 = 0xFFFFFFFF);
};
struct ImGuiContext;
struct ImGuiStyle { float WindowRounding = 0; float FrameRounding = 0; ImVec2 WindowPadding; ImVec2 FramePadding; ImVec4 Colors[ImGuiCol_COUNT]; };
struct ImGuiSizeCallbackData { ImVec2 CurrentSize; ImVec2 DesiredSize; };
struct ImRect { ImVec2 Min, Max; ImRect() {} ImRect(const ImVec2& a, const ImVec2& b) : Min(a), Max(b) {} ImRect(float l, float t, float r, float b2) : Min(l, t), Max(r, b2) {} float GetWidth() const { return Max.x - Min.x; }
    ImVec2 GetCenter() const { return ImVec2((Min.x + Max.x) * .5f, (Min.y + Max.y) * .5f); }
    ImVec2 GetTL() const { return Min; }
    ImVec2 GetBR() const { return Max; }
    void ClipWith(const ImRect&) {}
    bool Overlaps(const ImRect&) const { return true; } float GetHeight() const { return Max.y - Min.y; } bool Contains(const ImVec2&) const { return true; } };
namespace ImGui {
    ImFont* GetFont();
    float GetFontSize();
    ImGuiWindow* FindWindowByID(unsigned int);
    ImGuiWindow* FindWindowByName(const char*);
    ImGuiWindow* GetCurrentWindow();
    void SetWindowFocus(const char*);
    bool IsWindowFocused(int = 0);
    bool IsMouseClicked(int, bool = true);
    int GetKeyIndex(const char*);
    ImVec2 GetWindowPos();
    ImVec2 GetWindowSize();
    float GetTextLineHeight();
    float GetFrameHeight();
    ImVec2 GetCursorScreenPos();
    void SetCursorScreenPos(const ImVec2&);
    void Dummy(const ImVec2&);
    bool SmallButton(const char*);
    bool CollapsingHeader(const char*, ImGuiWindowFlags = 0);
    bool TreeNode(const char*);
    void TreePop();
    void OpenPopup(const char*, ImGuiWindowFlags = 0);
    bool BeginPopup(const char*, ImGuiWindowFlags = 0);
    void EndPopup();
    bool Selectable(const char*, bool = false, ImGuiWindowFlags = 0, const ImVec2& = ImVec2());
    bool InputText(const char*, char*, size_t, ImGuiInputTextFlags = 0);
    bool InputFloat(const char*, float*, float = 1, float = 0, const char* = 0);
    ImGuiIO& GetIO();
    float GetTime();
    ImVec4 ColorConvertU32ToFloat4(ImU32);
    void PushStyleColor(ImGuiCol, const ImVec4&);
    void PopStyleColor(int = 1);
    bool Begin(const char*, bool* = 0, ImGuiWindowFlags = 0);
    void End();
    void SetNextWindowPos(const ImVec2&, ImGuiDir = ImGuiDir_None, const ImVec2& = ImVec2());
    void SetNextWindowSize(const ImVec2&, ImGuiDir = ImGuiDir_None);
    void Text(const char*, ...);
    void TextWrapped(const char*, ...);
    bool Button(const char*, const ImVec2& = ImVec2());
    bool Checkbox(const char*, bool*);
    bool SliderFloat(const char*, float*, float, float, const char* = 0);
    bool SliderInt(const char*, int*, int, int, const char* = 0);
    bool BeginCombo(const char*, const char*, ImGuiWindowFlags = 0);
    void EndCombo();
    bool Combo(const char*, int*, const char* const*, int, int = -1);
    void SameLine(float = 0, float = -1);
    void Spacing();
    void Separator();
    void Dummy(const ImVec2&);
    ImVec2 GetContentRegionAvail();
    void PushFont(ImFont*);
    void PopFont();
    void PushTextWrapPos(float = 0);
    void PopTextWrapPos();
    void SetTooltip(const char*, ...);
    bool IsItemHovered();
    void PushID(const char*);
    void ClearActiveID();
    void SetActiveID(unsigned int, ImGuiWindow*);
    bool IsItemActive();
    bool IsWindowAppearing();
    void ColorConvertRGBtoHSV(float, float, float, float*, float*, float*);
    void ColorConvertHSVtoRGB(float, float, float, float*, float*, float*);
    void PushID(int);
    void PopID();
    void TextDisabled(const char*, ...);
    void TextUnformatted(const char*, const char* = 0);
}

