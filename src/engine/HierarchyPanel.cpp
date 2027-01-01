#include "ProjectPanel.h"
#include "HierarchyPanel.h"
#include "imgui/imgui.h"
#include <algorithm>
#include <filesystem>

namespace
{
    const ImVec4 mint(0.32f, 0.88f, 0.78f, 1);
    const ImVec4 coral(1, .54f, .46f, 1);

    std::string label(const GameObject& node)
    {
        if (!node.name.empty()) return node.name;
        if (node.renderer) return std::filesystem::path(node.renderer->model).filename().string();
        return node.id;
    }

}

void HierarchyPanel::CancelDrag()
{
    drag.clear();
    pressed.clear();
    cancelled = true;
}

void HierarchyPanel::Reveal(const std::string& id)
{
    generation = scene.generation;
    selection = id;
    scrollToSelection = true;
    error.clear();
    for (auto* item = scene.Find(id); item && item->parent; )
    {
        item = &scene.nodes[*item->parent];
        collapsed.erase(item->id);
    }
}

void HierarchyPanel::Target(const std::string& id)
{
    if (ImGui::BeginDragDropTarget())
    {
        if (ImGui::AcceptDragDropPayload("PINGU_OBJ")) assetParent = id;
        ImGui::EndDragDropTarget();
    }
    // Hover ownership can remain with the source until mouse-up. Hit-test
    // the clipped target rectangle independently of the active widget.
    if (drag.empty() || !ImGui::IsMouseHoveringRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax())) return;
    LocalTransform candidate;
    std::string reason;
    const bool valid = scene.CanMove(drag, id, candidate, reason);
    ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
        ImGui::GetColorU32(valid ? mint : coral), 3, 0, 2);
    if (!valid) ImGui::SetTooltip("%s", reason.c_str());
    if (ImGui::IsMouseReleased(0))
    {
        if (valid)
        {
            pending = SceneEdit{SceneEdit::Kind::Move, generation, drag, id};
            collapsed.erase(id);
            selection = drag;
        }
        else error = reason;
    }
}

void HierarchyPanel::Row(const GameObject& node, int depth)
{
    ImGui::PushID(static_cast<int>(&node - scene.nodes.data()));
    const float h = ImGui::GetFrameHeight();
    const float indent = (std::min)(depth * 13.f, ImGui::GetContentRegionAvail().x * .45f);
    const auto start = ImGui::GetCursorScreenPos();
    auto* draw = ImGui::GetWindowDrawList();
    for (float x = 6; x < indent; x += 13)
        draw->AddLine({start.x+x, start.y-4}, {start.x+x, start.y+h+4}, IM_COL32(70, 91, 109, 170));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + indent);
    if (node.children.empty()) ImGui::Dummy({h, h});
    else if (ImGui::ArrowButton("##expand", collapsed.count(node.id) ? ImGuiDir_Right : ImGuiDir_Down))
    {
        if (!collapsed.erase(node.id)) collapsed.insert(node.id);
    }
    ImGui::SameLine();
    const bool inherited = node.parent && !scene.nodes[*node.parent].effectiveVisible;
    if (inherited) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, .5f);
    bool visible = node.visible;
    if (ImGui::Checkbox("##visible", &visible))
        pending = SceneEdit{SceneEdit::Kind::Visibility, generation, node.id, {}, visible};
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", inherited ?
        "Hidden by an ancestor. This checkbox changes local visibility." : "Show or hide this branch");

    ImGui::SameLine();
    const float width = (std::max)(16.f, ImGui::GetContentRegionAvail().x - h - 5);
    const auto pos = ImGui::GetCursorScreenPos();
    if (ImGui::Selectable("##label", node.id == selection, 0, {width, h})) selection = node.id;
    if (scrollToSelection && node.id == selection)
    {
        ImGui::SetScrollHereY(.5f);
        scrollToSelection = false;
    }
    if (!cancelled && ImGui::IsItemClicked()) pressed = node.id;
    const auto name = label(node);
    if (node.light)
    {
        const auto gold = IM_COL32(255, 201, 88, 255);
        draw->AddCircleFilled({pos.x+9, pos.y+9}, 5, gold);
        draw->AddLine({pos.x+6,pos.y+16}, {pos.x+12,pos.y+16}, gold, 2);
    }
    draw->PushClipRect(pos, {pos.x+width, pos.y+h}, true);
    draw->AddText({pos.x+(node.light ? 22.f : 3.f), pos.y+5}, ImGui::GetColorU32(ImGuiCol_Text), name.c_str());
    draw->PopClipRect();
    if (ImGui::IsItemHovered() && drag.empty() && !ImGui::IsMouseDown(0))
        ImGui::SetTooltip("%s  /  %s%s", name.c_str(), node.id.c_str(), inherited ? "\nHidden by an ancestor" : "");
    Target(node.id);
    if (inherited) ImGui::PopStyleVar();

    ImGui::SameLine();
    if (ImGui::InvisibleButton("##delete", {h,h})) deleting = node.id;
    const auto p = ImGui::GetItemRectMin();
    const auto color = ImGui::GetColorU32(ImGui::IsItemHovered() ? coral : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    draw->AddRect({p.x+7,p.y+9}, {p.x+16,p.y+18}, color, 1);
    draw->AddLine({p.x+5,p.y+6}, {p.x+18,p.y+6}, color, 2);
    draw->AddLine({p.x+10,p.y+4}, {p.x+13,p.y+4}, color, 2);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Delete branch...");
    ImGui::PopID();
    if (!collapsed.count(node.id))
        for (auto child : node.children) Row(scene.nodes[child], depth + 1);
}

void HierarchyPanel::Draw(bool stacked)
{
    if (generation != scene.generation)
    {
        generation = scene.generation;
        selection.clear();
        deleting.clear();
        collapsed.clear();
        pending.reset();
        error.clear();
        CancelDrag();
    }
    const int key = ImGui::GetKeyIndex(ImGuiKey_Escape);
    const bool escape = key >= 0 && ImGui::IsKeyPressed(key, false);
    if (escape) CancelDrag();
    if (!ImGui::IsMouseDown(0)) cancelled = false;
    if (!cancelled && !pressed.empty() && ImGui::IsMouseDragging(0)) drag = pressed;
    ImGui::TextColored(mint, "HIERARCHY");
    ImGui::SameLine();
    if (project) project->SaveButton();
    else ImGui::TextDisabled("Project scene");
    ImGui::Button("Scene   |   Drop here to move to root", {-1, 26});
    Target({});
    if (!error.empty())
    {
        ImGui::PushStyleColor(ImGuiCol_Text, coral);
        ImGui::TextWrapped("%s", error.c_str());
        ImGui::PopStyleColor();
    }
    const float space = ImGui::GetContentRegionAvail().y;
    const float footer = stacked && HasSelection() ? space * .57f : 24.f;
    if (ImGui::BeginChild("Tree", {0, (std::max)(68.f, space - footer)}, true))
    {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {5, 4});
        for (const auto& node : scene.nodes)
            if (!node.parent) Row(node, 0);
        if (scene.nodes.empty()) ImGui::TextDisabled("Empty scene");
        ImGui::PopStyleVar();
    }
    ImGui::EndChild();
    if (stacked && HasSelection())
    {
        if (ImGui::BeginChild("Inspector", {0, 0}, true)) Inspector();
        ImGui::EndChild();
    }
    else ImGui::TextDisabled("Select to inspect. Drag a name to move.");
    if (!ImGui::IsMouseDown(0)) { drag.clear(); pressed.clear(); }
    else if (!drag.empty())
        ImGui::GetForegroundDrawList()->AddText({ImGui::GetIO().MousePos.x+14, ImGui::GetIO().MousePos.y+14},
            ImGui::GetColorU32(mint), drag.c_str());

    if (!deleting.empty() && !ImGui::IsPopupOpen("Delete branch?")) ImGui::OpenPopup("Delete branch?");
    if (ImGui::BeginPopupModal("Delete branch?", nullptr,
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings))
    {
        const auto* item = scene.Find(deleting);
        if (item)
        {
            ImGui::Text("Delete %s (%s)?", label(*item).c_str(), item->id.c_str());
            ImGui::Text("Descendants to remove: %d", static_cast<int>(scene.BranchSize(*item)-1));
            ImGui::TextDisabled("Undo with Ctrl+Z.");
        }
        if (ImGui::Button("Cancel", {120,26}) || escape || !item)
        {
            deleting.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (ImGui::Button("Delete", {120,26}) && !deleting.empty())
        {
            pending = SceneEdit{SceneEdit::Kind::Delete, generation, deleting, {}};
            deleting.clear();
            selection.clear();
            CancelDrag();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
