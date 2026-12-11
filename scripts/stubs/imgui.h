#pragma once
// a syntax-check stub of Dear ImGui for the sandbox: the panel includes <imgui.h> for its
// types; the real build has the vendored one. Only what settings_panel.cpp references.
struct ImFont {};
struct ImVec2 { float x = 0, y = 0; };
struct ImVec4 { float x = 0, y = 0, z = 0, w = 0; };
struct ImGuiIO { ImFont* FontDefault = nullptr; float FontGlobalScale = 1; float FontSize = 1; bool FontAllowUserScaling = false; };
struct ImDrawList;
struct ImGuiContext;
enum ImGuiWindowFlags_ { ImGuiWindowFlags_None = 0 };
enum ImGuiCol_ { ImGuiCol_WindowBg = 0, ImGuiCol_Text = 1, ImGuiCol_COUNT = 2 };
enum ImGuiDir_ { ImGuiDir_None = -1, ImGuiDir_Left = 0, ImGuiDir_Right = 1, ImGuiDir_Up = 2, ImGuiDir_Down = 3 };
typedef int ImGuiWindowFlags; typedef int ImGuiCol; typedef int ImGuiDir;
struct ImGuiStyle { float WindowRounding = 0; float FrameRounding = 0; ImVec2 WindowPadding; ImVec2 FramePadding; ImVec4 Colors[ImGuiCol_COUNT]; };
enum ImGuiSliderFlags_ { ImGuiSliderFlags_None = 0 };
enum ImGuiInputTextFlags_ { ImGuiInputTextFlags_None = 0 };
typedef int ImGuiSliderFlags; typedef int ImGuiInputTextFlags;
struct ImGuiSizeCallbackData { ImVec2 CurrentSize; ImVec2 DesiredSize; };
