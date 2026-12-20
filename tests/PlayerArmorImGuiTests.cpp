#include "../Draw/PlayerArmorDisplay.h"
#include "../Imgui/IMGUI/imgui_freetype.h"
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace font {
ImFont* calibri_bold = nullptr;
ImFont* calibri_bold_hint = nullptr;
ImFont* calibri_regular = nullptr;
ImFont* pixel_7_small = nullptr;
ImFont* icomoon = nullptr;
ImFont* icomoon_default = nullptr;
ImFont* icomoon_menu = nullptr;
}

void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

int main()
{
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(1920.0f, 1080.0f);
    io.DeltaTime = 1.0f / 60.0f;
    ImFontConfig cfg;
    cfg.FontBuilderFlags = ImGuiFreeTypeBuilderFlags_ForceAutoHint |
        ImGuiFreeTypeBuilderFlags_LightHinting | ImGuiFreeTypeBuilderFlags_LoadColor |
        ImGuiFreeTypeBuilderFlags_Bitmap;
    ImFont* drawFont = io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/msyhbd.ttc", 16.0f,
                                                &cfg, io.Fonts->GetGlyphRangesChineseFull());
    Require(drawFont != nullptr && io.Fonts->Build(), "application font did not load");
    const auto* separator = drawFont->FindGlyphNoFallback('|');
    Require(separator && separator->Visible, "separator glyph missing or invisible");
    io.Fonts->SetTexID(reinterpret_cast<ImTextureID>(1));
    ImGui::NewFrame();
    ImDrawList* list = ImGui::GetForegroundDrawList();

    const ImU32 expected[] = {
        IM_COL32(160, 160, 160, 255), IM_COL32(255, 255, 255, 255),
        IM_COL32(80, 200, 120, 255), IM_COL32(64, 160, 255, 255),
        IM_COL32(186, 85, 255, 255), IM_COL32(255, 215, 0, 255),
        IM_COL32(255, 64, 64, 255),
    };
    int cases = 0;
    for (int level = 0; level <= 6; ++level) {
        for (float fontSize : { 14.0f, 18.0f }) {
            const int bodyLevel = level == 0 ? 0 : 7 - level;
            const auto label = player_armor::MakeLabel(level, 45.0f, bodyLevel, 120.0f);
            const ImU32 colors[] = { expected[level], expected[1], expected[bodyLevel] };
            int segment = 0;
            std::string rendered;
            const float playerTop = 100.0f + cases * 60.0f;
            player_armor::TopLabelLayout top(200.0f, playerTop, fontSize, true);
            const auto textSize = ImGui::CountTextSize(drawFont, label.Text().c_str(), fontSize);
            const ImVec2 origin = top.Next(textSize.x);
            player_armor::DrawLabel(drawFont, fontSize, origin, label,
                [&](const ImVec2& pos, ImU32 color, const char* text) {
                    Require(segment < 3 && color == colors[segment], "incorrect live segment color");
                    const ImColor converted(color);
                    Require(static_cast<ImU32>(converted) == color, "outline wrapper changed color");
                    list->AddText(drawFont, fontSize, ImVec2(pos.x - 1.0f, pos.y - 1.0f),
                                  IM_COL32(20, 20, 20, 255), text);
                    const int first = list->VtxBuffer.Size;
                    list->AddText(drawFont, fontSize, pos, converted, text);
                    const int glyphCount = static_cast<int>(std::strlen(text));
                    Require(list->VtxBuffer.Size - first == glyphCount * 4,
                            "text did not produce the expected glyph vertices");
                    for (int i = first; i < list->VtxBuffer.Size; ++i)
                        Require(list->VtxBuffer[i].col == colors[segment], "incorrect vertex color");
                    rendered += text;
                    ++segment;
                });
            Require(segment == 3 && rendered == label.Text(), "live text differs from label");
            if (level == 0) Require(rendered == "0|0", "empty armor row disappeared");
            else Require(rendered == "45|120", "unexpected durability string");
            const char* weapon = "M4A1";
            const auto weaponSize = ImGui::CountTextSize(drawFont, weapon, fontSize);
            const auto weaponPos = top.Next(weaponSize.x);
            Require(origin.y + fontSize < playerTop - 8.0f, "armor overlaps top health bar");
            Require(weaponPos.y + fontSize < origin.y, "weapon overlaps armor row");
            Require(weaponPos.x + weaponSize.x * 0.5f == 200.0f, "weapon is not centered");
            const int firstWeaponVertex = list->VtxBuffer.Size;
            list->AddText(drawFont, fontSize, weaponPos, IM_COL32(255, 255, 255, 255), weapon);
            Require(list->VtxBuffer.Size - firstWeaponVertex == 16, "weapon glyphs not drawn");
            ++cases;
        }
    }
    ImGui::Render();
    Require(ImGui::GetDrawData()->TotalVtxCount > 0, "empty ImGui output");
    std::cout << "PASS: " << cases << " real ImGui/font cases; separator visible; "
                 "six tier vertex colors; empty 0|0 row; top armor/weapon layout; outlined color conversion\n";
    ImGui::DestroyContext();
}
