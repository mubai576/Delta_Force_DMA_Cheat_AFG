#include  "esp_preview.h"
#include "../../Function/Logger.h"


void esp_preview::fill_box(const ImVec2& pos, const ImVec2& size)
{
    box.position = pos;
    box.size = size;
}

void esp_preview::fill_areas()
{
    area_rect[area_top] = ImRect(box.position - ImVec2(0, area_size), box.position + ImVec2(box.size.x, 0));
    area_rect[area_bottom] = ImRect(box.position + ImVec2(0, box.size.y), box.position + box.size + ImVec2(0, area_size));
    area_rect[area_left] = ImRect(box.position - ImVec2(area_size, 0), box.position + ImVec2(0, box.size.y));
    area_rect[area_right] = ImRect(box.position + ImVec2(box.size.x, 0), box.position + box.size + ImVec2(area_size, 0));

    hovered_area = area_none;

    for (int i = 0; i < IM_ARRAYSIZE(area_rect); i++)
    {
        if (ImGui::IsMouseHoveringRect(area_rect[i].Min, area_rect[i].Max)) hovered_area = i;
    }

}

void esp_preview::fill_buffers()
{
    std::fill(std::begin(bars_buffer), std::end(bars_buffer), 0);
    std::fill(std::begin(texts_buffer), std::end(texts_buffer), 0);

}

void esp_preview::initialize_preview(const ImVec2& pos, const ImVec2& size, bool render_text, bool render_bar)
{
    player_armor::NormalizePreviewItems(text, position_top);
    fill_box(pos, size);
    fill_areas();
    fill_buffers();

    if (render_bar)
        for (int i = 0; i < esp->bar.size(); i++) esp->render_bar(esp->bar.at(i), bar_type);

    if (render_text)
        for (int i = 0; i < esp->text.size(); i++) esp->render_text(esp->text.at(i));

    esp->render_box(box_type);
}

void esp_preview::render_box(int type)
{
    const ImVec2 box_pos = box.position;
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (type == 0)
    {
        ImGui::GetWindowDrawList()->AddRect(box.position, box.position + box.size, box_col, 0);

    }
    else if (type == 1)
    {
        ImGui::GetWindowDrawList()->AddLine( box.position, box.position + ImVec2(0, box.size.y / 3), box_col);
        ImGui::GetWindowDrawList()->AddLine( box.position, box.position + ImVec2(box.size.x / 3, 0), box_col);

        ImGui::GetWindowDrawList()->AddLine( box.position + ImVec2(box.size.x * 2 / 3, 0), box.position + ImVec2(box.size.x, 0), box_col);
        ImGui::GetWindowDrawList()->AddLine( box.position + ImVec2(box.size.x, 0), box.position + ImVec2(box.size.x, box.size.y / 3), box_col);

        ImGui::GetWindowDrawList()->AddLine( box.position + ImVec2(box.size.x, box.size.y * 2 / 3), box.position + box.size, box_col);
        ImGui::GetWindowDrawList()->AddLine( box.position + box.size, box.position + box.size - ImVec2(box.size.x / 3, 0), box_col);

        ImGui::GetWindowDrawList()->AddLine( box.position + ImVec2(box.size.x / 3, box.size.y), ImVec2(box.position.x, box.position.y + box.size.y), box_col);
        ImGui::GetWindowDrawList()->AddLine( ImVec2(box.position.x, box.position.y + box.size.y), box.position + ImVec2(0, box.size.y * 2 / 3), box_col);
    }


    if (ImGui::IsMouseHoveringRect(box.position, box.position + box.size) && ImGui::IsMouseClicked(1) && ImGui::IsWindowHovered())
    {
        ImGui::OpenPopup("render_box_settings_popup");
    }

    if (ImGui::BeginPopup("render_box_settings_popup"))
    {
        ImGui::BeginChild(true, "render_box_settings_child", "d", ImVec2(200, 140));

        if (ImGui::ColorEdit4("2D BOX INVis color", (float*)&box_col, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaPreview));

        if (ImGui::ColorEdit4("2D BOX UNVis color", (float*)&box_uncol, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaPreview));

        const char* boxtype[] = {"corners","default"};

        ImGui::Combo("type", &box_type, boxtype, IM_ARRAYSIZE(boxtype));

        ImGui::EndChild(true);

        ImGui::EndPopup();
    }
}

namespace font
{
    extern ImFont* calibri_bold_hint;
}

namespace c
{
    extern ImVec4 accent;
}

void esp_preview::render_text(item_state& state)
{
    ImGui::PushFont(font::calibri_bold_hint);  // 使用指定字体

    const float text_spacing = 0.f;
    const ImVec2 text_size = ImGui::CountTextSize(font::calibri_bold_hint, state.name.c_str(), 14);
    const ImVec2 box_pos = box.position - ImGui::GetWindowPos();
    const auto drawText = [&](const ImVec2& position) {
        if (player_armor::IsPreviewLabel(state.name)) {
            const auto label = player_armor::MakeLabel(4, 45.0f, 3, 12.0f);
            player_armor::DrawLabel(font::calibri_bold_hint, 14.0f, position, label,
                [](const ImVec2& pos, ImU32 color, const char* text) {
                    ImGui::GetWindowDrawList()->AddText(font::calibri_bold_hint, 14.0f, pos, color, text);
                });
        } else {
            ImGui::GetWindowDrawList()->AddText(font::calibri_bold_hint, 14.0f, position,
                                               ImGui::GetColorU32(state.color), state.name.c_str());
        }
    };

   
    bool is_top = (state.position == position_top);
    bool is_bottom = (state.position == position_bottom);
    bool is_top_or_bottom = is_top || is_bottom;
    // 获取相同位置的所有文本并按数字编号排序
    std::vector<item_state*> same_position_items;
    for (auto& item : text) {
        if (item.position == state.position) {
            same_position_items.push_back(&item);
        }
    }

    // 按数字编号排序
    std::sort(same_position_items.begin(), same_position_items.end(),
        [](const item_state* a, const item_state* b) {
            return a->number < b->number;
        });

    int total_items = same_position_items.size();
    // 获取当前文本在排序后的列表中的索引
    int current_index = 0;
    for (int i = 0; i < same_position_items.size(); i++) {
        if (same_position_items[i]->name == state.name) {
            current_index = i;
            break;
        }
    }
    // 计算位置
    ImVec2 new_pos;

    // 如果是顶部或底部且启用了合并
    if ((is_top && merge_top_enabled) || (is_bottom && merge_bottom_enabled)) {
        int merge_count = is_top ? merge_top_count : merge_bottom_count;
        int row = current_index / merge_count;

        // 计算当前行的所有文本和它们的总宽度
        float row_total_width = 0.f;
        int items_in_row = 0;
        std::vector<float> item_widths;

        // 计算当前行的实际内容和总宽度
        for (int i = row * merge_count; i < std::min((row + 1) * merge_count, total_items); i++) {
            ImVec2 item_size = ImGui::CountTextSize(font::calibri_bold_hint, same_position_items[i]->name.c_str(), 14);
            item_widths.push_back(item_size.x);
            row_total_width += item_size.x;
            items_in_row++;
        }

        // 添加间距（n-1个间距）
        if (items_in_row > 1) {
            row_total_width += (items_in_row - 1) * text_spacing;
        }

        // 计算当前行在容器中的起始x坐标（基于实际总宽度居中）
        float start_x = box_pos.x + (box.size.x - row_total_width) / 2;

        // 计算当前项的x偏移
        float x_offset = 0.f;
        for (int i = 0; i < current_index % merge_count; i++) {
            x_offset += item_widths[i] + text_spacing;
        }

        if (is_top) {
            // 顶部合并 - 从下往上排列
            new_pos = ImVec2(
                start_x + x_offset,
                box_pos.y - ((total_items + merge_count - 1) / merge_count - row) * text_size.y * 1.2f
            );
        }
        else {
            // 底部合并 - 从上往下排列
            new_pos = ImVec2(
                start_x + x_offset,
                box_pos.y + box.size.y + row * text_size.y * 1.2f
            );
        }
    }
    else {
        // 普通模式下的位置计算
        ImVec2 pos_offset[] = {
            ImVec2(0.f, texts_buffer[state.position] * -14 - bars_buffer[state.position] * 10),
            ImVec2(0.f, texts_buffer[state.position] * 14 + bars_buffer[state.position] * 8),
            ImVec2(bars_buffer[state.position] * -8, texts_buffer[state.position] * 14),
            ImVec2(bars_buffer[state.position] * 8, texts_buffer[state.position] * 14),
        };
        ImVec2 positions[] = {
            ImVec2(box_pos.x + box.size.x / 2 - text_size.x / 2, box_pos.y - text_size.y) + pos_offset[position_top],
            ImVec2(box_pos.x + box.size.x / 2 - text_size.x / 2, box_pos.y + box.size.y) + pos_offset[position_bottom],
            ImVec2(box_pos.x - text_size.x, box_pos.y) + pos_offset[position_left],
            ImVec2(box_pos.x + box.size.x, box_pos.y) + pos_offset[position_right],
        };
        new_pos = positions[state.position];
    }
    // 平滑过渡到新位置
    state.location.x = ImLerp(state.location.x, new_pos.x, ImGui::GetIO().DeltaTime * 15.f);
    state.location.y = ImLerp(state.location.y, new_pos.y, ImGui::GetIO().DeltaTime * 15.f);

    if (state.swapped) {
        if (abs(state.location.x - new_pos.x) < 1.f && abs(state.location.y - new_pos.y) < 1.f) {
            state.swapped = false;
        }
    }

    if (!(is_top && merge_top_enabled) && !(is_bottom && merge_bottom_enabled)) {
        texts_buffer[state.position]++;
    }



    // 计算文本的矩形区域
    ImRect rect = ImRect(ImGui::GetWindowPos() + state.location, ImGui::GetWindowPos() + state.location + ImGui::CountTextSize(font::calibri_bold_hint, state.name.c_str(), 14));

    state.rect = rect;  // 更新文本的矩形区域

    // 如果鼠标悬停在文本上并且点击了左键，设置文本为激活状态
    if (ImGui::IsMouseHoveringRect(rect.Min, rect.Max) && ImGui::IsMouseClicked(0) && ImGui::IsWindowHovered())
        state.active = true;

    // 如果鼠标悬停在文本上，添加阴影效果
    if (ImGui::IsMouseHoveringRect(rect.Min, rect.Max) && ImGui::IsWindowHovered())
    {
        ImGui::GetWindowDrawList()->AddShadowRect(rect.Min, rect.Max, ImGui::GetColorU32(c::accent, 0.8f), 18, ImVec2(0, 0));
        ImGui::GetWindowDrawList()->AddRect(rect.Min, rect.Max, ImGui::GetColorU32(c::accent, 0.6f));
    }

    // 如果文本处于激活状态
    if (state.active)
    {
        // 在鼠标位置绘制文本
        drawText(ImGui::GetMousePos() - ImVec2(text_size.x / 2, text_size.y / 2));

        // 检查是否与其他文本交换位置
        for (auto& stored : text) {
            if (stored.name == state.name || stored.position != state.position || stored.swapped)
                continue;

            if (ImGui::IsMouseHoveringRect(stored.rect.Min, stored.rect.Max))
            {
                std::swap(state, stored);  // 交换两个文本的状态

                state.active = false;
                state.swapped = true;

                stored.active = true;
                stored.swapped = true;
            }
        }

        // 如果鼠标悬停在某个区域上，更新文本的位置
        if (hovered_area != area_none)
        {
            state.position = hovered_area;
        }

        // 如果鼠标释放左键，取消激活状态
        if (ImGui::IsMouseReleased(0))
        {
            state.active = false;
        }
    }

    // 如果文本不处于激活状态，直接在指定位置绘制文本
    if (!state.active)
        drawText(rect.Min);

    ImGui::PopFont();  // 恢复之前的字体

    ImGui::PushID(state.name.c_str());  // 使用文本名称作为ID

    // 如果鼠标悬停在文本上并且点击了右键，打开设置弹窗
    if (ImGui::IsMouseHoveringRect(rect.Min, rect.Max) && ImGui::IsMouseClicked(1) && ImGui::IsWindowHovered())
    {
        ImGui::OpenPopup("render_text_settings_popup");
    }

    // 显示设置弹窗
    if (ImGui::BeginPopup("render_text_settings_popup"))
    {
        ImGui::BeginChild(true, state.name.c_str(), "d", ImVec2(200, 160));
        // 如果是顶部或底部，添加合并控制选项
        if (is_top_or_bottom)
        {
            ImGui::Separator();
            if (is_top) {
                ImGui::Checkbox(u8"顶部启用合并", &merge_top_enabled);
                if (merge_top_enabled) {
                    ImGui::SliderInt(u8"顶部合并数量", &merge_top_count, 1, 10);
                }
            }
            if (is_bottom) {
                ImGui::Checkbox(u8"底部启用合并", &merge_bottom_enabled);
                if (merge_bottom_enabled) {
                    ImGui::SliderInt(u8"底部合并数量", &merge_bottom_count, 1, 10);
                }
            }
        }

        ImGui::EndChild(true);

        ImGui::EndPopup();
    }
    ImGui::PopID();
}

void esp_preview::render_bar(item_state& state, int type)
{
    const float bar_size = 3.f;
    const ImVec2 box_pos = box.position - ImGui::GetWindowPos();
    //ImGuiWindow* window = ImGui::GetCurrentWindow();

    ImVec2 pos_offset[]
    {
        ImVec2(0.f, bars_buffer[state.position]),
        ImVec2(0.f, bars_buffer[state.position]),
        ImVec2(bars_buffer[state.position], 0.f),
        ImVec2(bars_buffer[state.position], 0.f),
    };

    bars_buffer[state.position]++;

    ImVec2 positions[]
    {
        ImVec2(box_pos.x, box_pos.y - 3.f - bar_size) + pos_offset[position_top],
        ImVec2(box_pos.x, box_pos.y + box.size.y + 3.f) + pos_offset[position_bottom],
        ImVec2(box_pos.x - 3.f - bar_size, box_pos.y) + pos_offset[position_left],
        ImVec2(box_pos.x + box.size.x + 3.f, box_pos.y) + pos_offset[position_right],
    };

    ImVec2 bar_sizes[]
    {
        ImVec2(box.size.x, bar_size),
        ImVec2(box.size.x, bar_size),
        ImVec2(bar_size, box.size.y),
        ImVec2(bar_size, box.size.y),
    };

    state.location.x = ImLerp(state.location.x, positions[state.position].x, ImGui::GetIO().DeltaTime *15.f);
    state.location.y = ImLerp(state.location.y, positions[state.position].y, ImGui::GetIO().DeltaTime *15.f);

    if (state.swapped) {
        if (abs(state.location.x - positions[state.position].x) < 1.f && abs(state.location.y - positions[state.position].y) < 1.f) {
            state.swapped = false;
        }
    }

    ImRect rect = ImRect(ImGui::GetWindowPos() + state.location, ImGui::GetWindowPos() + state.location + bar_sizes[state.position]);
    state.rect = rect;

    if (ImGui::IsMouseHoveringRect(rect.Min, rect.Max) && ImGui::IsMouseClicked(0) && ImGui::IsWindowHovered())
        state.active = true;

    if (ImGui::IsMouseHoveringRect(rect.Min, rect.Max) && ImGui::IsWindowHovered())
    {
        ImGui::GetWindowDrawList()->AddShadowRect(rect.Min, rect.Max, ImGui::GetColorU32(c::accent, 0.8f), 18, ImVec2(0, 0));
        ImGui::GetWindowDrawList()->AddRect(rect.Min, rect.Max, ImGui::GetColorU32(c::accent, 0.6f));

    }

    if (state.active)
    {
        ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetMousePos() - ImVec2(rect.GetWidth() / 2, rect.GetHeight() / 2), ImGui::GetMousePos() + ImVec2(rect.GetWidth() / 2, rect.GetHeight() / 2), ImGui::GetColorU32(state.color));

        for (auto& stored : bar) {
            if (stored.name == state.name || stored.position != state.position || stored.swapped) continue;

            if (ImGui::IsMouseHoveringRect(stored.rect.Min, stored.rect.Max))
            {
                std::swap(state, stored);

                state.active = false;
                state.swapped = true;

                stored.active = true;
                stored.swapped = true;
            }
        }

        if (hovered_area != area_none)
        {
            state.position = hovered_area;
        }

        if (ImGui::IsMouseReleased(0))
        {
            state.active = false;
        }
    }

    if (!state.active)
    {
        if (state.position == position_left || state.position == position_right)
        {
            if(bar_type == 0)
                ImGui::GetWindowDrawList()->AddRectFilledMultiColor(rect.Min, rect.Max, ImGui::GetColorU32(state.color), ImGui::GetColorU32(state.color), ImColor(252, 245, 222), ImColor(252, 245, 222));
            else if (bar_type == 1)
                ImGui::GetWindowDrawList()->AddRectFilled(rect.Min, rect.Max, ImGui::GetColorU32(state.color));

            float interval = rect.GetHeight() / 7;

            for (int i = 1; i <= 6; i++)
            {
                ImVec2 start = ImVec2(rect.Min.x, rect.Min.y + i * interval);
                ImVec2 end = ImVec2(rect.Max.x, rect.Min.y + i * interval);
                ImGui::GetWindowDrawList()->AddLine(start, end, IM_COL32(0, 0, 0, 255), 1.0f);
            }
        }
        if (state.position == position_top || state.position == position_bottom)
        {

            if (bar_type == 0)
                ImGui::GetWindowDrawList()->AddRectFilledMultiColor(rect.Min, rect.Max, ImGui::GetColorU32(state.color),ImColor(252, 245, 222), ImColor(252, 245, 222),ImGui::GetColorU32(state.color));
            else if (bar_type == 1)
                ImGui::GetWindowDrawList()->AddRectFilled(rect.Min, rect.Max, ImGui::GetColorU32(state.color));


            float interval = rect.GetWidth() / 7; 

            for (int i = 1; i <= 6; i++)
            {
                ImVec2 start = ImVec2(rect.Min.x + i * interval, rect.Min.y);
                ImVec2 end = ImVec2(rect.Min.x + i * interval, rect.Max.y);
                ImGui::GetWindowDrawList()->AddLine(start, end, IM_COL32(0, 0, 0, 255), 1.0f);
            }
        }
    }


    ImGui::PushID(state.name.c_str());

    if (ImGui::IsMouseHoveringRect(rect.Min, rect.Max) && ImGui::IsMouseClicked(1) && ImGui::IsWindowHovered())
    {
        //ImGui::OpenPopup("render_bar_settings_popup");
    }

    if (ImGui::BeginPopup("render_bar_settings_popup"))
    {
        ImGui::BeginChild(true, state.name.c_str(), "d", ImVec2(200, 160));

        float color[4] = { state.color.x, state.color.y, state.color.z, state.color.w };
        if (ImGui::ColorEdit4(state.name.c_str(), color, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaPreview))
        {
            state.color = ImVec4(color[0], color[1], color[2], color[3]);
        }

        const char* bartype[] = { "multicolor","default" };

        ImGui::Combo("type", &bar_type, bartype, IM_ARRAYSIZE(bartype));

        ImGui::EndChild(true);

        ImGui::EndPopup();
    }
    ImGui::PopID();

}
void esp_preview::aaa(item_state state, preview_box box,std::string name) {
    ImVec2 FontSize = ImGui::CalcTextSize(name.c_str());
    const ImVec2 text_size = ImGui::CalcTextSize(name.c_str());
    const ImVec2 box_pos = box.position;//坐标

    
    /*ImVec2 pos_offset[]
    {
        ImVec2(0.f, texts_buffer[state.position] * -15.f - bars_buffer[state.position] * 8.f),
        ImVec2(0.f, texts_buffer[state.position] * 15.f + bars_buffer[state.position] * 8.f),
        ImVec2(bars_buffer[state.position] * -8.f, texts_buffer[state.position] * 15.f),
        ImVec2(bars_buffer[state.position] * 8.f, texts_buffer[state.position] * 15.f),
    };*/
    
    //bar导致的Y轴和X轴间距很大
    ImVec2 pos_offset[]
    {
        ImVec2(0.f, texts_buffer[state.position] * -FontSize.y - bars_buffer[state.position] * FontSize.x),
        ImVec2(0.f, texts_buffer[state.position] * FontSize.y + bars_buffer[state.position] * FontSize.x),
        ImVec2(bars_buffer[state.position] * -FontSize.x, texts_buffer[state.position] * FontSize.y),
        ImVec2(bars_buffer[state.position] * FontSize.x, texts_buffer[state.position] * FontSize.y),
    };//处于四个角的第x个，然后x*字体长度，但是拖动那边有bug，会导致position的位置不更新到拖到的位置

    texts_buffer[state.position]++;

    LOG_TRACE("Preview", "state.position %s %d", state.name.c_str(), state.position);
    //处于四个角x位置时，应该绘制在何处
    ImVec2 positions;
    switch (state.position)
    {
        case 0:
            positions = ImVec2(box_pos.x + (box.size.x / 2) - text_size.x / 2, box_pos.y - text_size.y) + pos_offset[position_top];
            break;
        case 1:
            positions = ImVec2(box_pos.x + (box.size.x / 2) - text_size.x / 2, box_pos.y + box.size.y) + pos_offset[position_bottom];
            break;
        case 2:
            positions = ImVec2(box_pos.x - text_size.x, box_pos.y) + pos_offset[position_left];
            break;
        case 3:
            positions = ImVec2(box_pos.x + box.size.x, box_pos.y) + pos_offset[position_right];
            break;
    default:
        break;
    }
    
    ImDrawList* Draw = ImGui::GetForegroundDrawList();
    Draw->AddText(0, 0, positions, ImGui::GetColorU32(state.color),name.c_str());
}

// 前置声明
struct item_state;
class ESPRenderer;
namespace esp_utils {
    // 计算指定行的宽度和各项宽度
    std::pair<float, std::vector<float>> calculate_row_width(
        const std::vector<item_state*>& items,
        int row_start,
        int row_end,
        float font_size
    )
    {
        float total_width = 0.0f;
        std::vector<float> item_widths;

        for (int i = row_start; i < row_end && i < items.size(); i++) {
            ImVec2 text_size = ImGui::CountTextSize(
                font::calibri_bold_hint,
                items[i]->name.c_str(),
                font_size
            );
            item_widths.push_back(text_size.x);
            total_width += text_size.x;
        }

        // 添加项间距
        if (!item_widths.empty()) {
            total_width += (item_widths.size() - 1);
        }

        return { total_width, item_widths };
    }
    // 获取相同位置的所有项并按编号排序
    std::vector<item_state*> get_sorted_items_by_position(
        const std::vector<item_state>& all_items,
        int position)
    {
        std::vector<item_state*> result;
        for (const auto& item : all_items) {
            if (item.position == position && !item.name.empty()) {
                result.push_back(const_cast<item_state*>(&item));
            }
        }

        std::sort(result.begin(), result.end(),
            [](const item_state* a, const item_state* b) {
                return a->number < b->number;
            });

        return result;
    }
    // 计算合并后的位置
    ImVec2 calculate_merged_position(
        item_state& item,
        const std::vector<item_state*>& same_pos_items,
        const preview_box& box,
        float text_height,
        float font_size,
        bool is_top,
        int merge_count)
    {
        // 查找当前项在列表中的索引
        auto it = std::find_if(same_pos_items.begin(), same_pos_items.end(),
            [&item](const item_state* i) { return i == &item; });

        if (it == same_pos_items.end()) {
            return { 0, 0 }; // 默认位置
        }

        int current_index = std::distance(same_pos_items.begin(), it);
        int row = current_index / merge_count;

        // 计算当前行的宽度
        int row_start = row * merge_count;
        int row_end = (row + 1) * merge_count;

        auto [row_width, item_widths] = calculate_row_width(
            same_pos_items, row_start, row_end, font_size);

        // 计算行起始位置（水平居中）
        float start_x = box.position.x + (box.size.x - row_width) / 2;

        // 计算当前项的水平偏移
        float x_offset = 0.0f;
        for (int i = 0; i < (current_index % merge_count); i++) {
            x_offset += item_widths[i] + 3.0f;
        }

        // 计算垂直位置
        float y_pos;
        if (is_top) {
            // 从下往上排列，防止与方框重叠
            y_pos = box.position.y - text_height * (row + 1);
        }
        else {
            // 从上往下排列
            y_pos = box.position.y + box.size.y + text_height * row;
        }

        return { start_x + x_offset, y_pos };
    }
    // 计算常规位置
    ImVec2 calculate_regular_position(
        int position,
        const preview_box& box,
        float text_width,
        float text_height,
        int& counter)
    {
        counter++;

        switch (position) {
        case 0: // 顶部
            return {
                box.position.x + (box.size.x / 2) - text_width / 2,
                box.position.y - text_height - ((counter - 1) * text_height)
            };
        case 1: // 底部
            return {
                box.position.x + (box.size.x / 2) - text_width / 2,
                box.position.y + box.size.y + ((counter - 1) * text_height)
            };
        case 2: // 左侧
            return {
                box.position.x - 8 - text_width,
                box.position.y + ((counter - 1) * text_height)
            };
        case 3: // 右侧
            return {
                box.position.x + box.size.x,
                box.position.y + ((counter - 1) * text_height)
            };
        default:
            return { 0, 0 };
        }
    }
}
