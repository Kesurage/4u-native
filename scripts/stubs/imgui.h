// The offline whole-tree syntax check's Dear ImGui stub: every type, enum and member the
// app_native tree references (settings_panel.cpp + the renderers). The real build uses
// the vendored imgui (mh4n/port/app/third_party/imgui); this header only needs to declare
// the same names so the sandbox can type-check the whole tree without the NDK.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdarg>

typedef uint32_t ImU32;
typedef uint16_t ImWchar;
typedef unsigned int ImGuiID;
typedef void* ImTextureID;
#define IM_COL32(R,G,B,A) (((ImU32)(A)<<24)|((ImU32)(B)<<16)|((ImU32)(G)<<8)|(ImU32)(R))
#define IM_COL32_A_MASK 0xFF000000
#define IM_ARRAYSIZE(_ARR) ((int)(sizeof(_ARR) / sizeof(*(_ARR))))
#define IM_PI 3.14159265358979323846f
static inline int ImTextCharToUtf8(char* buf, unsigned int in_char) { if (buf) buf[0] = (char)in_char; return in_char < 0x80 ? 1 : 2; }

// ---- the vectors + basic types
template <typename T> struct ImVector { int Size = 0; int Capacity = 0; T* Data = nullptr; T& operator[](int i) { return Data[i]; } T* begin() { return Data; } T* end() { return Data + Size; } const T* begin() const { return Data; } const T* end() const { return Data + Size; } void push_back(const T& v) { } void clear() { Size = 0; } };
struct ImVec2 { float x = 0, y = 0; ImVec2() {} ImVec2(float a, float b) : x(a), y(b) {}
    bool operator>=(const ImVec2& o) const { return x >= o.x && y >= o.y; }
    bool operator<=(const ImVec2& o) const { return x <= o.x && y <= o.y; }
    bool operator>(const ImVec2& o) const { return x > o.x && y > o.y; }
    bool operator<(const ImVec2& o) const { return x < o.x && y < o.y; }
    ImVec2 operator+(const ImVec2& o) const { return ImVec2(x + o.x, y + o.y); }
    ImVec2 operator-(const ImVec2& o) const { return ImVec2(x - o.x, y - o.y); }
    ImVec2 operator*(float f) const { return ImVec2(x * f, y * f); }
    ImVec2 operator/(float f) const { return ImVec2(x / f, y / f); }
};
struct ImVec4 { float x = 0, y = 0, z = 0, w = 0; ImVec4() {} ImVec4(float a, float b, float c, float d) : x(a), y(b), z(c), w(d) {} };
struct ImRect { ImVec2 Min, Max; ImRect() {} ImRect(const ImVec2& a, const ImVec2& b) : Min(a), Max(b) {} ImRect(float l, float t, float r, float b) : Min(l, t), Max(r, b) {} ImVec2 GetCenter() const { return ImVec2((Min.x + Max.x) * .5f, (Min.y + Max.y) * .5f); } float GetWidth() const { return Max.x - Min.x; } ImVec2 GetSize() const { return ImVec2(Max.x - Min.x, Max.y - Min.y); } float GetHeight() const { return Max.y - Min.y; } ImVec2 GetTL() const { return Min; } ImVec2 GetBR() const { return Max; } void ClipWith(const ImRect&) {} void ClipWithFull(const ImRect&) {} bool Contains(const ImVec2&) const { return true; } bool Overlaps(const ImRect&) const { return true; } bool IsInverted() const { return false; } };

// ---- the enums (the members the tree names)
enum ImGuiWindowFlags_ { ImGuiWindowFlags_None = 0, ImGuiWindowFlags_NoTitleBar = 1, ImGuiWindowFlags_NoResize = 2, ImGuiWindowFlags_NoMove = 4, ImGuiWindowFlags_NoScrollbar = 8, ImGuiWindowFlags_NoScrollWithMouse = 16, ImGuiWindowFlags_NoCollapse = 32, ImGuiWindowFlags_AlwaysAutoResize = 64, ImGuiWindowFlags_NoBackground = 128, ImGuiWindowFlags_NoSavedSettings = 256, ImGuiWindowFlags_NoMouseInputs = 512, ImGuiWindowFlags_MenuBar = 1024, ImGuiWindowFlags_HorizontalScrollbar = 2048, ImGuiWindowFlags_NoFocusOnAppearing = 4096, ImGuiWindowFlags_NoBringToFrontOnFocus = 8192, ImGuiWindowFlags_NoNavInputs = 65536, ImGuiWindowFlags_NoNavFocus = 131072, ImGuiWindowFlags_NoNav = 196608, ImGuiWindowFlags_UnsavedDocument = 262144, ImGuiWindowFlags_NoDocking = 524288, ImGuiWindowFlags_ChildWindow = 1048576, ImGuiWindowFlags_Tooltip = 2097152, ImGuiWindowFlags_Popup = 4194304, ImGuiWindowFlags_Modal = 8388608, ImGuiWindowFlags_ChildMenu = 16777216 };
typedef int ImGuiWindowFlags;
enum ImGuiCol_ { ImGuiCol_Text = 0, ImGuiCol_TextDisabled, ImGuiCol_WindowBg, ImGuiCol_ChildBg, ImGuiCol_PopupBg, ImGuiCol_Border, ImGuiCol_BorderShadow, ImGuiCol_FrameBg, ImGuiCol_FrameBgHovered, ImGuiCol_FrameBgActive, ImGuiCol_TitleBg, ImGuiCol_TitleBgActive, ImGuiCol_TitleBgCollapsed, ImGuiCol_MenuBarBg, ImGuiCol_ScrollbarBg, ImGuiCol_ScrollbarGrab, ImGuiCol_ScrollbarGrabHovered, ImGuiCol_ScrollbarGrabActive, ImGuiCol_CheckMark, ImGuiCol_SliderGrab, ImGuiCol_SliderGrabActive, ImGuiCol_Button, ImGuiCol_ButtonHovered, ImGuiCol_ButtonActive, ImGuiCol_Header, ImGuiCol_HeaderHovered, ImGuiCol_HeaderActive, ImGuiCol_Separator, ImGuiCol_SeparatorHovered, ImGuiCol_SeparatorActive, ImGuiCol_ResizeGrip, ImGuiCol_ResizeGripHovered, ImGuiCol_ResizeGripActive, ImGuiCol_Tab, ImGuiCol_TabHovered, ImGuiCol_TabActive, ImGuiCol_TabUnfocused, ImGuiCol_TabUnfocusedActive, ImGuiCol_PlotLines, ImGuiCol_PlotLinesHovered, ImGuiCol_PlotHistogram, ImGuiCol_PlotHistogramHovered, ImGuiCol_TableHeaderBg, ImGuiCol_TableBorderStrong, ImGuiCol_TableBorderLight, ImGuiCol_TableRowBg, ImGuiCol_TableRowBgAlt, ImGuiCol_TextSelectedBg, ImGuiCol_DragDropTarget, ImGuiCol_NavHighlight, ImGuiCol_NavWindowingDimBg, ImGuiCol_NavWindowingHighlight, ImGuiCol_ModalWindowDimBg, ImGuiCol_COUNT };
typedef int ImGuiCol;
enum ImGuiDir_ { ImGuiDir_None = -1, ImGuiDir_Left = 0, ImGuiDir_Right = 1, ImGuiDir_Up = 2, ImGuiDir_Down = 3 };
typedef int ImGuiDir;
enum ImDrawFlags_ { ImDrawFlags_None = 0, ImDrawFlags_Closed = 1, ImDrawFlags_RoundCornersAll = 2, ImDrawFlags_RoundCornersNone = 4, ImDrawFlags_RoundCornersTop = 8, ImDrawFlags_RoundCornersBottom = 16, ImDrawFlags_RoundCornersLeft = 32, ImDrawFlags_RoundCornersRight = 64, ImDrawFlags_RoundCornersTopLeft = 128, ImDrawFlags_RoundCornersTopRight = 256, ImDrawFlags_RoundCornersBottomLeft = 512, ImDrawFlags_RoundCornersBottomRight = 1024 };
typedef int ImDrawFlags;
enum ImGuiStyleVar_ { ImGuiStyleVar_None = 0, ImGuiStyleVar_FramePadding = 1, ImGuiStyleVar_Alpha = 2, ImGuiStyleVar_DisabledAlpha = 3, ImGuiStyleVar_WindowPadding = 4, ImGuiStyleVar_WindowRounding = 5, ImGuiStyleVar_WindowBorderSize = 6, ImGuiStyleVar_WindowMinSize = 7, ImGuiStyleVar_ItemSpacing = 8, ImGuiStyleVar_ItemInnerSpacing = 9, ImGuiStyleVar_IndentSpacing = 10, ImGuiStyleVar_FrameBorderSize = 11, ImGuiStyleVar_FrameRounding = 12, ImGuiStyleVar_CellPadding = 13, ImGuiStyleVar_ButtonTextAlign = 14, ImGuiStyleVar_SelectableTextAlign = 15 };
typedef int ImGuiStyleVar;
enum ImGuiCond_ { ImGuiCond_None = 0, ImGuiCond_Always = 1, ImGuiCond_Once = 2, ImGuiCond_FirstUseEver = 4, ImGuiCond_Appearing = 8 };
typedef int ImGuiCond;
enum ImGuiSliderFlags_ { ImGuiSliderFlags_None = 0, ImGuiSliderFlags_AlwaysClamp = 1, ImGuiSliderFlags_Logarithmic = 2, ImGuiSliderFlags_NoInput = 4 };
typedef int ImGuiSliderFlags;
enum ImGuiInputTextFlags_ { ImGuiInputTextFlags_None = 0, ImGuiInputTextFlags_CharsDecimal = 1, ImGuiInputTextFlags_CharsHexadecimal = 2, ImGuiInputTextFlags_Password = 4, ImGuiInputTextFlags_ReadOnly = 8 };
typedef int ImGuiInputTextFlags;
enum ImGuiScrollFlags_ { ImGuiScrollFlags_None = 0, ImGuiScrollFlags_KeepVisibleEdgeY = 1, ImGuiScrollFlags_NoScrollParent = 2 };
enum ImGuiMouseButton_ { ImGuiMouseButton_Left = 0, ImGuiMouseButton_Right = 1, ImGuiMouseButton_Middle = 2, ImGuiMouseButton_COUNT = 3 };
enum ImGuiItemFlags_ { ImGuiItemFlags_None = 0, ImGuiItemFlags_ButtonRepeat = 1, ImGuiItemFlags_Disabled = 2, ImGuiItemFlags_NoNav = 4 };
typedef int ImGuiItemFlags;
enum ImGuiButtonFlags_ { ImGuiButtonFlags_None = 0, ImGuiButtonFlags_MouseButtonLeft = 1, ImGuiButtonFlags_MouseButtonRight = 2, ImGuiButtonFlags_MouseButtonMiddle = 4, ImGuiButtonFlags_PressedOnClick = 8, ImGuiButtonFlags_PressedOnClickRelease = 16, ImGuiButtonFlags_PressedOnClickReleaseAnywhere = 32, ImGuiButtonFlags_PressedOnRelease = 64, ImGuiButtonFlags_PressedOnDoubleClick = 128, ImGuiButtonFlags_Repeat = 512, ImGuiButtonFlags_AllowOverlap = 2048 };
typedef int ImGuiButtonFlags;
enum ImGuiHoveredFlags_ { ImGuiHoveredFlags_None = 0, ImGuiHoveredFlags_ChildWindows = 1, ImGuiHoveredFlags_RootWindow = 2, ImGuiHoveredFlags_AllowWhenBlockedByActiveItem = 4, ImGuiHoveredFlags_ForTooltip = 8 };
typedef int ImGuiHoveredFlags;
enum ImGuiSelectableFlags_ { ImGuiSelectableFlags_None = 0, ImGuiSelectableFlags_AllowDoubleClick = 1, ImGuiSelectableFlags_SpanAllColumns = 2 };
typedef int ImGuiSelectableFlags;
enum ImGuiTreeNodeFlags_ { ImGuiTreeNodeFlags_None = 0, ImGuiTreeNodeFlags_Leaf = 1, ImGuiTreeNodeFlags_NoTreePushOnOpen = 2, ImGuiTreeNodeFlags_DefaultOpen = 4, ImGuiTreeNodeFlags_SpanAvailWidth = 8 };
typedef int ImGuiTreeNodeFlags;
enum ImGuiChildFlags_ { ImGuiChildFlags_None = 0, ImGuiChildFlags_Border = 1, ImGuiChildFlags_AlwaysUseWindowPadding = 2, ImGuiChildFlags_AutoResizeX = 16, ImGuiChildFlags_AutoResizeY = 32, ImGuiChildFlags_AlwaysAutoResize = 64, ImGuiChildFlags_FrameStyle = 128 };
typedef int ImGuiChildFlags;
enum ImGuiTableFlags_ { ImGuiTableFlags_None = 0, ImGuiTableFlags_Resizable = 1, ImGuiTableFlags_RowBg = 2, ImGuiTableFlags_Borders = 4 };
typedef int ImGuiTableFlags;
enum ImGuiInputFlags_ { ImGuiInputFlags_None = 0, ImGuiInputFlags_LockThisFrame = 1, ImGuiInputFlags_LockUntilRelease = 2 };
typedef int ImGuiInputFlags;
enum ImGuiConfigFlags_ { ImGuiConfigFlags_None = 0, ImGuiConfigFlags_IsTouchScreen = 1, ImGuiConfigFlags_NavEnableGamepad = 2, ImGuiConfigFlags_NavEnableKeyboard = 4 };
typedef int ImGuiConfigFlags;
enum ImGuiKey_ { ImGuiKey_None = 0, ImGuiKey_Tab = 1, ImGuiKey_LeftArrow = 2, ImGuiKey_RightArrow = 3, ImGuiKey_UpArrow = 4, ImGuiKey_DownArrow = 5, ImGuiKey_PageUp = 6, ImGuiKey_PageDown = 7, ImGuiKey_Home = 8, ImGuiKey_End = 9, ImGuiKey_Insert = 10, ImGuiKey_Delete = 11, ImGuiKey_Backspace = 12, ImGuiKey_Space = 13, ImGuiKey_Enter = 14, ImGuiKey_Escape = 15, ImGuiKey_LeftCtrl = 16, ImGuiKey_LeftShift = 17, ImGuiKey_LeftAlt = 18, ImGuiKey_LeftSuper = 19, ImGuiKey_RightCtrl = 20, ImGuiKey_RightShift = 21, ImGuiKey_RightAlt = 22, ImGuiKey_RightSuper = 23, ImGuiKey_Menu = 24, ImGuiKey_0 = 25, ImGuiKey_1 = 26, ImGuiKey_2 = 27, ImGuiKey_3 = 28, ImGuiKey_4 = 29, ImGuiKey_5 = 30, ImGuiKey_6 = 31, ImGuiKey_7 = 32, ImGuiKey_8 = 33, ImGuiKey_9 = 34, ImGuiKey_A = 35, ImGuiKey_B = 36, ImGuiKey_C = 37, ImGuiKey_D = 38, ImGuiKey_E = 39, ImGuiKey_F = 40, ImGuiKey_G = 41, ImGuiKey_H = 42, ImGuiKey_I = 43, ImGuiKey_J = 44, ImGuiKey_K = 45, ImGuiKey_L = 46, ImGuiKey_M = 47, ImGuiKey_N = 48, ImGuiKey_O = 49, ImGuiKey_P = 50, ImGuiKey_Q = 51, ImGuiKey_R = 52, ImGuiKey_S = 53, ImGuiKey_T = 54, ImGuiKey_U = 55, ImGuiKey_V = 56, ImGuiKey_W = 57, ImGuiKey_X = 58, ImGuiKey_Y = 59, ImGuiKey_Z = 60, ImGuiKey_F1 = 61, ImGuiKey_F2 = 62, ImGuiKey_F3 = 63, ImGuiKey_F4 = 64, ImGuiKey_F5 = 65, ImGuiKey_F6 = 66, ImGuiKey_F7 = 67, ImGuiKey_F8 = 68, ImGuiKey_F9 = 69, ImGuiKey_F10 = 70, ImGuiKey_F11 = 71, ImGuiKey_F12 = 72, ImGuiKey_Apostrophe = 73, ImGuiKey_Comma = 74, ImGuiKey_Minus = 75, ImGuiKey_Period = 76, ImGuiKey_Slash = 77, ImGuiKey_Semicolon = 78, ImGuiKey_Equal = 79, ImGuiKey_LeftBracket = 80, ImGuiKey_RightBracket = 81, ImGuiKey_Backslash = 82, ImGuiKey_GraveAccent = 83, ImGuiKey_CapsLock = 84, ImGuiKey_ScrollLock = 85, ImGuiKey_NumLock = 86, ImGuiKey_PrintScreen = 87, ImGuiKey_Pause = 88, ImGuiKey_Keypad0 = 89, ImGuiKey_Keypad1 = 90, ImGuiKey_Keypad2 = 91, ImGuiKey_Keypad3 = 92, ImGuiKey_Keypad4 = 93, ImGuiKey_Keypad5 = 94, ImGuiKey_Keypad6 = 95, ImGuiKey_Keypad7 = 96, ImGuiKey_Keypad8 = 97, ImGuiKey_Keypad9 = 98, ImGuiKey_KeypadDecimal = 99, ImGuiKey_KeypadDivide = 100, ImGuiKey_KeypadMultiply = 101, ImGuiKey_KeypadSubtract = 102, ImGuiKey_KeypadAdd = 103, ImGuiKey_KeypadEnter = 104, ImGuiKey_KeypadEqual = 105, ImGuiKey_AppBack = 106, ImGuiKey_AppForward = 107, ImGuiKey_GamepadL = 108, ImGuiKey_GamepadR = 109, ImGuiKey_GamepadL2 = 110, ImGuiKey_GamepadR2 = 111, ImGuiKey_GamepadFaceLeft = 112, ImGuiKey_GamepadFaceRight = 113, ImGuiKey_GamepadFaceUp = 114, ImGuiKey_GamepadFaceDown = 115, ImGuiKey_GamepadDpadLeft = 116, ImGuiKey_GamepadDpadRight = 117, ImGuiKey_GamepadDpadUp = 118, ImGuiKey_GamepadDpadDown = 119, ImGuiKey_GamepadLStickLeft = 120, ImGuiKey_GamepadLStickRight = 121, ImGuiKey_GamepadLStickUp = 122, ImGuiKey_GamepadLStickDown = 123, ImGuiKey_GamepadRStickLeft = 124, ImGuiKey_GamepadRStickRight = 125, ImGuiKey_GamepadRStickUp = 126, ImGuiKey_GamepadRStickDown = 127, ImGuiKey_ModCtrl = 128, ImGuiKey_ModShift = 129, ImGuiKey_ModAlt = 130, ImGuiKey_ModSuper = 131, ImGuiKey_MouseLeft = 132, ImGuiKey_MouseRight = 133, ImGuiKey_MouseMiddle = 134,  ImGuiKey_GamepadL1 = 200 + 0, ImGuiKey_GamepadR1 = 200 + 1, ImGuiKey_GamepadStart = 200 + 2, ImGuiKey_COUNT = 300 };
typedef int ImGuiKey;

// ---- the structs
struct ImFontAtlas;
struct ImFont {
    ImVec2 CalcTextSizeA(float, float, float, const char*, const char* = 0, const char** = 0);
    const char* CalcWordWrapPosA(float, const char*, const char*, float);
    float FontSize = 14.0f;
};
struct ImGuiIO {
    bool KeyCtrl = false, KeyShift = false, KeyAlt = false, KeySuper = false;
    bool WantCaptureKeyboard = false, WantCaptureMouse = false, WantTextInput = false, WantSaveIniSettings = false;
    ImVec2 MousePos; bool MouseDown[5] = {}; float MouseWheel = 0, MouseWheelH = 0; ImVec2 MouseDelta;
    float DeltaTime = 0; double Time = 0; int FrameCount = 0;
    ImVec2 DisplaySize; ImVec2 DisplayFramebufferScale; int DisplayWidth = 0, DisplayHeight = 0;
    ImFontAtlas* Fonts = nullptr; ImFont* FontDefault = nullptr;
    float FontGlobalScale = 1, FontSize = 1; bool FontAllowUserScaling = false;
    int ConfigFlags = 0;
    ImVector<ImWchar> InputQueueCharacters;
};
struct ImDrawVert { ImVec2 pos; ImVec2 uv; ImU32 col; };
struct ImDrawCmd { ImTextureID GetTexID() const; unsigned int ElemCount = 0; ImVec2 ClipRect; unsigned int VtxOffset = 0, IdxOffset = 0; };
struct ImDrawList {
    ImVector<ImDrawVert> VtxBuffer;
    ImVector<unsigned int> IdxBuffer;
    ImVector<ImDrawCmd> CmdBuffer;
    unsigned int _VtxCurrentIdx = 0;
    void AddRectFilled(const ImVec2&, const ImVec2&, ImU32, float rounding = 0);
    void AddRectFilledMultiColor(const ImVec2&, const ImVec2&, ImU32, ImU32, ImU32, ImU32);
    void AddCircleFilled(const ImVec2&, float, ImU32, int n = 12);
    void AddCircle(const ImVec2&, float, ImU32, int n = 12, float t = 1);
    void AddLine(const ImVec2&, const ImVec2&, ImU32, float t = 1);
    void AddRect(const ImVec2&, const ImVec2&, ImU32, float rounding = 0, float t = 1);
    void AddTriangleFilled(const ImVec2&, const ImVec2&, const ImVec2&, ImU32);
    void AddPolyline(const ImVec2*, int, ImU32, int, float);
    void AddQuadFilled(const ImVec2&, const ImVec2&, const ImVec2&, const ImVec2&, ImU32);
    void AddText(const ImVec2&, ImU32, const char*);
    void AddText(ImFont*, float, const ImVec2&, ImU32, const char*, const char* = 0, float = 0.0f, const ImVec4* = 0);
    void AddConvexPolyFilled(const ImVec2*, int, ImU32);
    void AddNgon(const ImVec2&, float, ImU32, int, float);
    void AddNgonFilled(const ImVec2&, float, ImU32, int);
    void AddEllipse(const ImVec2&, const ImVec2&, ImU32, int = 0, float = 0, float = 1);
    void AddEllipseFilled(const ImVec2&, const ImVec2&, ImU32, int = 0, float = 0);
    void AddImage(ImTextureID, const ImVec2&, const ImVec2&, const ImVec2& = ImVec2(), const ImVec2& = ImVec2(), ImU32 = 0xFFFFFFFF);
    void AddBezierCubic(const ImVec2&, const ImVec2&, const ImVec2&, const ImVec2&, ImU32, float);
    void PathLineTo(const ImVec2&);
    void PathStroke(ImU32, int flags = 0, float thickness = 1);
    void PathArcToFast(const ImVec2&, float, int, int, int);
    void PathArcTo(const ImVec2&, float, float, float, int = 10);
    void PathEllipticalArcTo(const ImVec2&, const ImVec2&, float, float, float, int = 0, float = 0);
    void PathClear();
    void PathFillConcave(ImU32);
    void PushClipRect(const ImVec2&, const ImVec2&, bool);
    void PushClipRectFullScreen();
    void PopClipRect();
};
struct ImFontAtlas { ImFont* AddFontFromFileTTF(const char*, float); ImVector<ImFont*> Fonts; ImFont* GetFontAtIndex(int); };
struct ImGuiStyle { float FontScaleDpi = 0; float FontScaleMain = 0;
    float WindowRounding = 0, FrameRounding = 0, GrabRounding = 0, TabRounding = 0, ScrollbarRounding = 0, PopupRounding = 0, LogRounding = 0, CheckboxRounding = 0, WindowBorderSize = 0, FrameBorderSize = 0, TabBarBorderSize = 0, IndentSpacing = 0, ColumnsMinSpacing = 0, ItemSpacing1 = 0, WindowTitleAlignX = 0, WindowPaddingX = 0, GrabMinSize = 0, GrabMaxSize = 0, Alpha = 1, DisabledAlpha = 1;
    ImVec2 WindowPadding, FramePadding, ItemSpacing, ItemInnerSpacing, CellPadding, WindowMinSize, WindowTitleAlign, ButtonTextAlign, SelectableTextAlign, TouchExtraPadding;
    ImVec4 Colors[ImGuiCol_COUNT];
};
struct ImGuiViewport { ImVec2 Pos; ImVec2 Size; ImVec2 WorkPos; ImVec2 WorkSize; float DpiScale = 1; unsigned int ID = 0; void* PlatformHandle = 0; void* RendererUserData = 0; void* PlatformUserData = 0; bool PlatformWindowMinimized = false; };
struct ImGuiContext;
struct ImDrawData { int Valid = 0; ImVec2 DisplaySize; int TotalIdxCount = 0, TotalVtxCount = 0; ImVector<ImDrawList*> CmdLists; int CmdListsCount = 0; };

// ---- the context (the fields settings_panel.cpp reads through g.)
struct ImGuiContext {
    ImGuiIO IO;
    ImGuiStyle Style;
    double Time = 0;
    int FrameCount = 0;
    void* HoveredWindow = 0;
    void* ActiveIdPreviousFrame = 0;
    void* NavWindow = 0;
    ImGuiID NavId = 0;
    int MouseButtonsDown = 0;
    ImVec2 MousePos2;
    void* CurrentNavId = 0;
};

// ---- the free functions (the ImGui:: members the tree calls)
struct ImGuiWindow;
namespace ImGui {
    ImGuiContext* CreateContext(ImFontAtlas* = 0);
    void DestroyContext(ImGuiContext* = 0);
    ImGuiContext* GetCurrentContext();
    void SetCurrentContext(ImGuiContext*);
    ImGuiIO& GetIO();
    ImGuiStyle& GetStyle();
    ImGuiContext& GetCurrentContextRef();
    float GetTime();
    long long GetFrameCount();
    double GetTimeDouble();
    void NewFrame();
    void EndFrame();
    void Render();
    ImDrawData* GetDrawData();
    void StyleColorsDark(ImGuiStyle* = 0);
    void StyleColorsLight(ImGuiStyle* = 0);
    ImFont* GetFont();
    float GetFontSize();
    ImVec2 CalcTextSize(const char*, const char* = 0, bool = false, float = -1.0f);
    bool Begin(const char*, bool* = 0, ImGuiWindowFlags = 0);
    void End();
    bool BeginChild(const char*, const ImVec2& = ImVec2(0, 0), ImGuiChildFlags = 0, ImGuiWindowFlags = 0);
    void EndChild();
    void BeginDisabled(bool = true);
    void EndDisabled();
    void PushItemFlag(int, bool);
    void PopItemFlag();
    void PushStyleColor(ImGuiCol, const ImVec4&);
    void PushStyleColor(ImGuiCol, ImU32);
    void PopStyleColor(int = 1);
    void PushStyleVar(int, float);
    void PushStyleVar(int, const ImVec2&);
    void PopStyleVar(int = 1);
    void PushFont(ImFont*, float = 0.0f);
    void PopFont();
    void PushID(const char*);
    void PushID(int);
    void PushID(const void*);
    void PopID();
    void Text(const char*, ...);
    void TextWrapped(const char*, ...);
    void TextDisabled(const char*, ...);
    void TextUnformatted(const char*, const char* = 0);
    bool Button(const char*, const ImVec2& = ImVec2());
    bool SmallButton(const char*);
    bool InvisibleButton(const char*, const ImVec2&, ImGuiButtonFlags = 0);
    bool Checkbox(const char*, bool*);
    bool SliderFloat(const char*, float*, float, float, const char* = 0, ImGuiSliderFlags = 0);
    bool SliderInt(const char*, int*, int, int, const char* = 0, ImGuiSliderFlags = 0);
    bool InputText(const char*, char*, size_t, ImGuiInputTextFlags = 0);
    bool InputFloat(const char*, float*, float = 1, float = 0, const char* = 0);
    bool BeginCombo(const char*, const char*, ImGuiWindowFlags = 0);
    void EndCombo();
    bool Combo(const char*, int*, const char* const*, int, int = -1);
    bool CollapsingHeader(const char*, ImGuiWindowFlags = 0);
    bool TreeNode(const char*);
    void TreePop();
    void OpenPopup(const char*, ImGuiWindowFlags = 0);
    bool BeginPopup(const char*, ImGuiWindowFlags = 0);
    void EndPopup();
    bool Selectable(const char*, bool = false, ImGuiSelectableFlags = 0, const ImVec2& = ImVec2());
    void SameLine(float = 0, float = -1);
    void Spacing();
    void Separator();
    void Dummy(const ImVec2&);
    void Image(ImTextureID, const ImVec2&, const ImVec2&, const ImVec2& = ImVec2(), const ImVec2& = ImVec2());
    bool ImageButton(const char*, ImTextureID, const ImVec2&, const ImVec2& = ImVec2(), const ImVec2& = ImVec2());
    ImVec2 GetContentRegionAvail();
    float GetContentRegionAvailX();
    ImVec2 GetWindowPos();
    ImVec2 GetWindowSize();
    float GetWindowWidth();
    float GetWindowHeight();
    ImVec2 GetCursorScreenPos();
    void SetCursorScreenPos(const ImVec2&);
    ImVec2 GetMousePos();
    ImVec2 GetMouseDragDelta(int = 0, float = 1);
    void ResetMouseDragDelta(int = 0, float = 0);
    bool IsItemHovered(ImGuiHoveredFlags = 0);
    bool IsItemActive();
    bool IsWindowHovered(ImGuiHoveredFlags = 0);
    bool IsWindowAppearing();
    bool IsMouseClicked(int, bool = true);
    bool IsMouseDown(int);
    bool IsMouseReleased(int);
    bool IsKeyPressed(ImGuiKey, bool = true);
    bool IsKeyReleased(ImGuiKey);
    int GetKey(ImGuiKey);
    void SetKeyOwner(ImGuiKey, ImGuiID, ImGuiInputFlags = 0);
    ImGuiID GetKeyOwner(ImGuiKey, ImGuiID = 0);
    void SetTooltip(const char*, ...);
    void SetNextWindowPos(const ImVec2&, ImGuiCond = ImGuiCond_Always, const ImVec2& = ImVec2());
    void SetNextWindowSize(const ImVec2&, ImGuiCond = ImGuiCond_Always);
    void SetNextWindowFocus();
    void SetWindowFocus(const char* = 0);
    void SetScrollY(float);
    void SetScrollY(struct ImGuiWindow*, float);
    float GetScrollY();
    void SetNextItemAllowOverlap();
    void SetNextItemWidth(float);
    void PushItemWidth(float);
    void PopItemWidth();
    float GetFrameHeight();
    float GetTextLineHeight();
    ImVec2 CalcItemSize(const ImVec2&, float = 0, float = 0);
    typedef int ImGuiScrollFlags_t;
    void ScrollToRect(struct ImGuiWindow*, const ImRect&, int = 0);
    ImGuiViewport* GetMainViewport();
    ImGuiWindow* FindWindowByID(ImGuiID);
    ImGuiWindow* FindWindowByName(const char*);
    ImGuiWindow* GetCurrentWindow();
    ImDrawList* GetBackgroundDrawList();
    ImDrawList* GetForegroundDrawList();
    void ClearActiveID();
    void SetActiveID(ImGuiID, ImGuiWindow*);
    void MarkIniSettingsDirty();
    void LoadIniSettingsFromDisk(const char*);
    void SaveIniSettingsToDisk(const char*);
    bool BeginTable(const char*, int, ImGuiTableFlags = 0, const ImVec2& = ImVec2(), float = 0);
    void EndTable();
    void TableNextRow(int = 0, float = 0);
    bool TableNextColumn();
    void TableSetupColumn(const char*, int = 0, float = 0);
    void TableHeadersRow();
    ImTextureID RegisterUserTexture(void*);
    void UnregisterUserTexture(ImTextureID);
    void ColorConvertRGBtoHSV(float, float, float, float*, float*, float*);
    void ColorConvertHSVtoRGB(float, float, float, float*, float*, float*);
    ImVec4 ColorConvertU32ToFloat4(ImU32);
}
