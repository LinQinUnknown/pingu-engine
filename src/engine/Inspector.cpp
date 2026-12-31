#include "HierarchyPanel.h"
#include "imgui/imgui.h"
#include <utility>

namespace
{
    const ImVec4 mint(.32f, .88f, .78f, 1);

    // Keep ImGui's edit buffer sized to the whole UTF-8 name, including pasted text.
    int resizeName(ImGuiInputTextCallbackData* data)
    {
        auto& name = *static_cast<std::string*>(data->UserData);
        name.resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = name.data();
        return 0;
    }

    bool axes(const char* title, glm::vec3& value, float step)
    {
        ImGui::TextDisabled("%s", title);
        ImGui::PushID(title);
        ImGui::SetNextItemWidth(-1);
        const bool changed = ImGui::DragFloat3("##xyz", &value.x, step, 0, 0, "%.3f");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("X   /   Y   /   Z     Drag or Ctrl-click to type");
        ImGui::PopID();
        return changed;
    }

    void worldValues(const glm::mat4& m)
    {
        const char* labels[] = {"Axis X", "Axis Y", "Axis Z", "Position"};
        for (int i : {3, 0, 1, 2})
            ImGui::Text("%-8s %8.2f %8.2f %8.2f", labels[i], m[i].x, m[i].y, m[i].z);
    }
}

bool HierarchyPanel::HasSelection() const
{
    return generation == scene.generation && !selection.empty() && scene.Find(selection);
}

void HierarchyPanel::Inspector()
{
    const auto* item = scene.Find(selection);
    if (!item || generation != scene.generation) return;
    const auto& node = *item;
    ImGui::PushID(static_cast<int>(&node - scene.nodes.data()));
    ImGui::TextColored(mint, "INSPECTOR");
    ImGui::SameLine();
    ImGui::TextDisabled("Live only");
    ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - 24);
    if (ImGui::SmallButton("X")) selection.clear();

    SceneEdit edit{SceneEdit::Kind::Inspect, generation, node.id, {}};
    auto& changes = edit.changes;
    std::string name = node.name;
    ImGui::SetNextItemWidth(-1);
    if (ImGui::InputTextWithHint("##name", "Display name", name.data(), name.capacity() + 1,
                                 ImGuiInputTextFlags_CallbackResize, resizeName, &name))
        changes.name = std::move(name);

    bool visible = node.visible;
    if (ImGui::Checkbox("Visible", &visible))
        pending = SceneEdit{SceneEdit::Kind::Visibility, generation, node.id, {}, visible};
    ImGui::SameLine();
    ImGui::TextDisabled("ID  %s", node.id.c_str());
    if (node.parent)
    {
        ImGui::TextWrapped("Parent   %s", scene.nodes[*node.parent].id.c_str());
        if (!scene.nodes[*node.parent].effectiveVisible) ImGui::TextDisabled("Hidden by ancestor");
    }

    constexpr auto open = ImGuiTreeNodeFlags_DefaultOpen;
    if (ImGui::CollapsingHeader("Transform   /   Local", open))
    {
        auto pose = node.local;
        bool changed = axes("Position", pose.position, .05f);
        changed |= axes("Rotation   /   degrees", pose.rotation, .5f);
        changed |= axes("Scale", pose.scale, .01f);
        if (ImGui::Button("Reset local transform", {-1, 0}))
        {
            pose = LocalTransform{};
            changed = true;
        }
        if (changed) changes.transform = pose;
    }
    if (ImGui::CollapsingHeader("World transform")) worldValues(node.world);

    if (node.light && ImGui::CollapsingHeader("Light", open))
    {
        auto color = node.light->color;
        ImGui::SetNextItemWidth(-1);
        if (ImGui::ColorEdit3("##light", &color.x)) changes.lightColor = color;
    }
    if (node.renderer && ImGui::CollapsingHeader("Mesh renderer", open))
    {
        const auto& renderer = *node.renderer;
        bool linked = node.light && !renderer.tint;
        if (node.light && ImGui::Checkbox("Use light color", &linked))
        {
            if (linked) changes.followLight = true;
            else changes.tint = node.light->color;
        }
        if (!linked)
        {
            auto tint = renderer.tint.value_or(node.light ? node.light->color : glm::vec3(1));
            ImGui::SetNextItemWidth(-1);
            if (ImGui::ColorEdit3("##tint", &tint.x)) changes.tint = tint;
        }
        ImGui::TextWrapped("Model   %s", renderer.model.c_str());
        if (!renderer.texturePath.empty()) ImGui::TextWrapped("Textures   %s", renderer.texturePath.c_str());
    }
    if (!node.scripts.empty() && ImGui::CollapsingHeader("Lua scripts", open))
        for (const auto& file : node.scripts) ImGui::BulletText("%s", file.c_str());

    if (changes.name || changes.transform || changes.lightColor || changes.tint || changes.followLight)
        pending = std::move(edit);
    ImGui::PopID();
}
