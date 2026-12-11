#pragma once
#include <imgui.h>
// the internal panel of Dear ImGui (the sandbox stub): what settings_panel.cpp uses
struct ImGuiWindow { ImVec2 Pos; ImVec2 Size; ImVec2 ContentSizeRect; float WindowBorderSize = 0; float FontDpiScale = 1; int ID = 0; ImVec2 ContentSize; struct ImDrawList* DrawList = 0; const char* Name = 0; bool SkipItems = false; ImVec2 Scroll; };
