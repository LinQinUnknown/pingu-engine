#include "ProjectPanel.h"
#include "imgui/imgui.h"
#include <algorithm>
#include <cstdio>

namespace fs = std::filesystem;
namespace
{
    const ImVec4 mint(.32f, .88f, .78f, 1);
    const ImVec4 amber(1, .77f, .4f, 1);

    // Keep ImGui IDs independent of user filenames, including embedded ##.
    bool entry(const ProjectFiles::Path& path, const char* badge, bool selected = false)
    {
        const auto start = ImGui::GetCursorScreenPos();
        const float width = ImGui::GetContentRegionAvail().x;
        const auto name = path.filename().u8string();
        ImGui::PushID(path.u8string().c_str());
        const bool clicked = ImGui::Selectable("##asset", selected, 0, {0, 20});
        auto* draw = ImGui::GetWindowDrawList();
        draw->PushClipRect(start, {start.x + width, start.y + 20}, true);
        draw->AddText({start.x+3,start.y+3}, ImGui::GetColorU32(*badge == 'D' ? amber : mint), badge);
        draw->AddText({start.x+38,start.y+3}, ImGui::GetColorU32(ImGuiCol_Text), name.c_str());
        draw->PopClipRect();
        ImGui::PopID();
        return clicked;
    }
}

void ProjectPanel::Toggle()
{
    open = !open;
    if (open && !files.Open(files.Folder())) files.Open({});
}

void ProjectPanel::Browse(const fs::path& path)
{
    selected.clear();
    if (path.empty()) { pickerError = "Choose a directory."; return; }
    auto list = ProjectFiles::List(path, pickerError);
    if (!pickerError.empty()) return;
    directory = path;
    sources = std::move(list);
    std::snprintf(location.data(), location.size(), "%s", path.u8string().c_str());
}

void ProjectPanel::Picker()
{
    const auto size = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSize({(std::min)(560.f, size.x-16), (std::min)(410.f, size.y-16)});
    if (!ImGui::BeginPopupModal("Import asset", nullptr, ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) return;
    if (ImGui::Button("Up")) Browse(directory.parent_path());
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-52);
    bool go = ImGui::InputText("##path", location.data(), location.size(), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button("Go") || go)
    {
        const auto path = fs::u8path(location.data());
        std::error_code ec;
        if (fs::is_regular_file(path, ec)) { selected = path; pickerError.clear(); }
        else Browse(path);
    }
    fs::path next;
    if (ImGui::BeginChild("Sources", {0, -68}, true))
    {
        for (const auto& source : sources)
            if (entry(source.path, source.folder ? "DIR" : "FILE", source.path == selected))
            {
                if (source.folder) next = source.path;
                else { selected = source.path; pickerError.clear(); }
            }
    }
    ImGui::EndChild();
    if (!next.empty()) Browse(next);
    if (!pickerError.empty()) ImGui::TextColored(amber, "%s", pickerError.c_str());
    else ImGui::TextDisabled("%s", selected.empty() ? "Select a file to copy" : selected.filename().u8string().c_str());
    if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
    ImGui::SameLine();
    if (ImGui::Button("Import"))
    {
        if (selected.empty()) pickerError = "Select a file first.";
        else if (files.Import(selected)) ImGui::CloseCurrentPopup();
        else pickerError = files.status;
    }
    ImGui::EndPopup();
}

void ProjectPanel::Draw(const InputSnapshot& input)
{
    const auto p = ImGui::GetWindowPos();
    const auto size = ImGui::GetWindowSize();
    for (const auto& drop : input.drops)
    {
        if (drop.x < p.x || drop.y < p.y || drop.x >= p.x+size.x || drop.y >= p.y+size.y ||
            ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) continue;
        size_t copied = 0;
        std::string failure;
        for (const auto& source : drop.paths)
        {
            if (files.Import(fs::u8path(source))) ++copied;
            else failure = files.status;
        }
        files.status = std::to_string(copied) + " imported. " + failure;
    }

    const bool importClicked = ImGui::Button("+", {28, 0});
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Import");
    if (importClicked)
    {
        auto home = files.Root().parent_path().parent_path().parent_path();
        Browse(directory.empty() ? home : directory);
        selected.clear();
        ImGui::OpenPopup("Import asset");
    }
    ImGui::SameLine();
    if (ImGui::Button("New folder"))
    {
        folderName.fill(0);
        files.status.clear();
        ImGui::OpenPopup("Create folder");
    }
    ImGui::SameLine();
    if (ImGui::Button("Up")) { files.Open(files.Folder().parent_path()); search.fill(0); }
    ImGui::SameLine();
    if (ImGui::Button("Refresh")) files.Open(files.Folder());
    ImGui::SameLine();
    SaveButton();
    if (size.x > 460)
    {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##filter", "Filter files", search.data(), search.size());
    }

    if (ImGui::BeginPopupModal("Create folder", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
    {
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        const bool submit = ImGui::InputText("Name", folderName.data(), folderName.size(), ImGuiInputTextFlags_EnterReturnsTrue);
        if (!files.status.empty()) ImGui::TextColored(amber, "%s", files.status.c_str());
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::SameLine();
        if ((ImGui::Button("Create") || submit) && files.CreateFolder(folderName.data()))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    Picker();

    if (ImGui::SmallButton("Assets")) { files.Open({}); search.fill(0); }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", files.Root().u8string().c_str());
    ImGui::SameLine();
    ImGui::TextColored(mint, "/ %s", files.Folder().generic_u8string().c_str());
    ImGui::SameLine();
    if (!files.status.empty())
    {
        ImGui::TextColored(amber, "%s", files.status.c_str());
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", files.status.c_str());
    }
    else ImGui::TextDisabled("Drop files here   /   Drag OBJ into the scene");

    fs::path next;
    const auto width = ImGui::GetContentRegionAvail().x;
    if (ImGui::BeginChild("Folders", { (std::min)(215.f, width*.32f), 0 }, true))
    {
        bool any = false;
        for (const auto& item : files.entries)
            if (item.folder)
            {
                any = true;
                if (entry(item.path, "DIR")) next = files.Folder() / item.path.filename();
            }
        if (!any) ImGui::TextDisabled("No subfolders");
    }
    ImGui::EndChild();
    if (!next.empty()) { files.Open(next); search.fill(0); }
    ImGui::SameLine();
    if (ImGui::BeginChild("Files", {0,0}, true))
    {
        bool any = false;
        for (const auto& item : files.entries)
        {
            if (item.folder || item.path.filename().u8string().find(search.data()) == std::string::npos) continue;
            any = true;
            const auto kind = ProjectFiles::Kind(item.path);
            const bool image = kind == AssetKind::Image;
            entry(item.path, image ? "IMG" : kind == AssetKind::Geometry ? "OBJ" : "FILE");
            if (kind != AssetKind::Other && ImGui::BeginDragDropSource())
            {
                const auto relative = (files.Folder() / item.path.filename()).generic_u8string();
                ImGui::SetDragDropPayload(image ? "PINGU_IMAGE" : "PINGU_OBJ", relative.c_str(), relative.size()+1);
                ImGui::TextUnformatted(relative.c_str());
                if (!image) ImGui::TextDisabled("Wheel: rotate   Ctrl: snap   Esc: cancel");
                ImGui::EndDragDropSource();
            }
            else if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", item.path.u8string().c_str());
        }
        if (!any) ImGui::TextDisabled("No files to display");
    }
    ImGui::EndChild();
}

void ProjectPanel::SaveButton()
{
    if (ImGui::SmallButton(scene.Dirty() ? "Save *###saveScene" : "Save###saveScene"))
        scene.requested = true;
    if (ImGui::IsItemHovered())
    {
        ImGui::BeginTooltip();
        ImGui::TextUnformatted("Save entire scene   Ctrl+S");
        if (!scene.error.empty()) ImGui::TextUnformatted(scene.error.c_str());
        ImGui::EndTooltip();
    }
}
