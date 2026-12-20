#define IMGUI_DEFINE_MATH_OPERATORS

#include "imgui.h"
#include "imgui_internal.h"
#include "../../Draw/PlayerArmorDisplay.h"


#include <vector>
#include <sstream>
#include <string>
#include <map>
#include <regex>
#include <unordered_map>
#include <unordered_set>
#include <array>
#include <nlohmann/json.hpp>
#include <fstream>
using namespace nlohmann;
struct preview_box
{
    ImVec2 position;
    ImVec2 size;
};


enum preview_area
{
    area_top,
    area_bottom,
    area_left,
    area_right,
    area_none
};

enum item_position
{
    position_top,
    position_bottom,
    position_left,
    position_right
};

struct item_state
{
    std::string name;
    ImVec4 color;
    int position;
    float size = 12;
    float colorfloat[4] = { 0.844965,1,0.248677,255 };
    int number;
    ImVec2 location;
    bool swapped;
    bool active;
    bool interact;
    ImRect rect = ImRect(ImVec2(0, 0), ImVec2(0, 0));
};

class esp_preview
{
public:
    bool merge_top_enabled = false;
    bool merge_bottom_enabled = false;
    int merge_top_count = 2;
    int merge_bottom_count = 2;

    std::vector<item_state> text =
    {
        { u8"[5]", ImVec4(1.f, 1.f, 1.f, 1.f), position_bottom },
        { u8"[威龙]", ImVec4(1.f, 1.f, 1.f, 1.f), position_bottom },
        { u8"玩家名称",ImVec4(1.f, 1.f, 1.f, 1.f), position_bottom},

        { u8"1337M", ImVec4(1.f, 1.f, 1.f, 1.f), position_bottom },

        { player_armor::kPreviewLabel, ImVec4(1.f, 1.f, 1.f, 1.f), position_top },
        { player_armor::kWeaponPreviewLabel, ImVec4(1.f, 1.f, 1.f, 1.f), position_top },
    };

    std::vector<item_state> bar =
    {
        { "HEALTH", ImVec4(132 / 255.f, 255 / 255.f, 152 / 255.f, 1.f), position_left },
    };

    void initialize_preview(const ImVec2& pos, const ImVec2& size, bool render_text, bool render_bar);
    void render_box(int type);
    void render_text(item_state& state);
    void render_bar(item_state& state, int type);
    void aaa(item_state state, preview_box box, std::string name);

public:
    preview_box box;
    ImRect area_rect[4];

    void fill_box(const ImVec2& pos, const ImVec2& size);
    void fill_areas();
    void fill_buffers();

    int texts_buffer[4] = { 0, 0, 0, 0 };
    int bars_buffer[4] = { 0, 0, 0, 0 };
    int hovered_area = area_none;

    ImColor box_col = {255,255,255,255};
    ImColor box_uncol = { 255,255,255,255 };
    float area_size = 80.f;

    int box_type = 0;
    int bar_type = 0;

    void Sava(const std::string& filename) {

        std::string name;
        ImVec4 color;
        int position;
        float size = 12;
        float colorfloat[4] = { 0.844965,1,0.248677,255 };

        int number;
        ImVec2 location;
        bool swapped;
        bool active;
        bool interact;
        ImRect rect = ImRect(ImVec2(0, 0), ImVec2(0, 0));

        json Str;
        for (const auto& d : text) Str["text"].push_back({
            {"name", d.name},
            {"color_r", d.color.x},
            {"color_g", d.color.y},
            {"color_b", d.color.z},
            {"color_a", d.color.w},
            {"position", d.position},
            {"size", d.size},
            {"colorfloat", {d.colorfloat[0], d.colorfloat[1],
                          d.colorfloat[2], d.colorfloat[3]}},
            {"number", d.number},
            {"location_x", d.location.x},
            {"location_y", d.location.y},
            {"swapped", d.swapped},
            {"active", d.active},
            {"interact", d.interact},
            {"rect_x1", d.rect.Min.x},
            {"rect_y1", d.rect.Min.y},
            {"rect_x2", d.rect.Max.x},
            {"rect_y2", d.rect.Max.y}
        });

        std::ofstream file(filename);
        file << Str.dump(4); // 缩进4个空格美化输出
        //不显示菜单了，不知道为啥!
    }

    std::vector<item_state> LoadFromJson(const std::string& filename) {
        std::ifstream file(filename);
        json j;
        file >> j;

        std::vector<item_state> result;
        for (const auto& item : j["text"]) {
            item_state d;
            d.name = item["name"];
            d.color.x = item["color_r"];
            d.color.y = item["color_g"];
            d.color.z = item["color_b"];
            d.color.w = item["color_a"];
            d.position = item["position"];
            d.size = item["size"];
            auto cf = item["colorfloat"];
            for (int i = 0; i < 4; i++) d.colorfloat[i] = cf[i];
            d.number = item["number"];
            d.location.x = item["location_x"];
            d.location.y = item["location_y"];
            d.swapped = item["swapped"];
            d.active = item["active"];
            d.interact = item["interact"];
            d.rect.Min.x = item["rect_x1"];
            d.rect.Min.y = item["rect_y1"];
            d.rect.Max.x = item["rect_x2"];
            d.rect.Max.y = item["rect_y2"];
            result.push_back(d);
        }
        player_armor::NormalizePreviewItems(result, position_top);
        return result;
    }

};

inline esp_preview* esp = new esp_preview();

namespace esp_utils {

    std::pair<float, std::vector<float>> calculate_row_width(
        const std::vector<item_state*>& items,
        int row_start,
        int row_end,
        float font_size
    );

    std::vector<item_state*> get_sorted_items_by_position(
        const std::vector<item_state>& all_items,
        int position);

    ImVec2 calculate_merged_position(
        item_state& item,
        const std::vector<item_state*>& same_pos_items,
        const preview_box& box,
        float text_height,
        float font_size,
        bool is_top,
        int merge_count);

    ImVec2 calculate_regular_position(
        int position,
        const preview_box& box,
        float text_width,
        float text_height,
        int& counter);
}
