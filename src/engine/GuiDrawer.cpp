#include "GuiDrawer.h"
#include "imgui/imgui_internal.h"
#include "HierarchyPanel.h"
#include "ProjectPanel.h"
#include "Engine.h"
#include "WindowSystem.h"
#include <algorithm>
#include <cmath>

namespace
{
    enum class Panel { None, Particles, Settings, Lua, Hierarchy };
    Panel active = Panel::Particles;
    bool photo = false, hideHud = false;
    struct Settings
    {
        bool vsync = true;
        bool wireframe = false;
        bool depth = true;
        bool cull = true;
        ImVec4 background{0.05f, 0.1f, 0.2f, 1.0f};
    };
    Settings settings;
    const ImVec4 accent(0.32f, 0.88f, 0.78f, 1);
    const ImVec4 selected(0.06f, 0.36f, 0.34f, 1);
    constexpr ImGuiWindowFlags fixed = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus;

    void applySettings()
    {
        glPolygonMode(GL_FRONT_AND_BACK, settings.wireframe ? GL_LINE : GL_FILL);
        if (settings.depth) glEnable(GL_DEPTH_TEST);
        else glDisable(GL_DEPTH_TEST);
        if (settings.cull)
        {
            glEnable(GL_CULL_FACE);
            glCullFace(GL_BACK);
        }
        else glDisable(GL_CULL_FACE);
    }

    void section(const char* label)
    {
        ImGui::Spacing();
        ImGui::TextColored(accent, "%s", label);
        ImGui::Separator();
    }

    void tab(const char* label, Panel panel, float width)
    {
        const bool current = active == panel;
        if (current) ImGui::PushStyleColor(ImGuiCol_Button, selected);
        if (ImGui::Button(label, ImVec2(width, 26)))
            active = current ? Panel::None : panel;
        if (current) ImGui::PopStyleColor();
    }

    using Command = ScriptingSystem::Command;

    void shortcut(const char* key, const char* description)
    {
        ImGui::TextColored(accent, "%s", key);
        if (ImGui::GetWindowWidth() >= 230) ImGui::SameLine(105);
        ImGui::TextWrapped("%s", description);
    }

    void photoPanel()
    {
        ImGui::TextUnformatted("Photo Mode");
        section("SHORTCUTS");
        shortcut("F10", "Hide or show the HUD");
        shortcut("Esc", "Exit and restore HUD");
        section("FREE CAMERA");
        ImGui::TextWrapped("Hold the right mouse button to look around and use these controls.");
        shortcut("W A S D", "Move");
        shortcut("Q / E", "Descend / ascend");
        shortcut("Left Shift", "Move faster");
        // Future photo adjustments belong below the camera controls.
    }

    Command luaPanel(const ScriptingSystem& scripts)
    {
        Command action = Command::Idle;
        const bool running = scripts.Count() > 0;
        const bool paused = scripts.Paused();
        ImGui::TextColored(running ? accent : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled),
            "%s  /  %d scripts", !running ? "STOPPED" : paused ? "PAUSED" : "RUNNING",
            static_cast<int>(scripts.Count()));
        ImGui::Spacing();
        if (ImGui::Button(running ? "Reload   F5" : "Start   F5", ImVec2(-1, 26)))
            action = Command::Reload;
        const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        ImGui::BeginDisabled(!running);
        if (ImGui::Button(paused ? "Resume" : "Pause", ImVec2(half, 26)))
            action = paused ? Command::Resume : Command::Pause;
        ImGui::SameLine();
        if (ImGui::Button("Stop", ImVec2(-1, 26))) action = Command::Stop;
        ImGui::EndDisabled();
        if (paused && ImGui::Button("Step one update", ImVec2(-1, 26)))
            action = Command::Step;

        section("SHORTCUTS");
        shortcut("F5", running ? "Reload scripts and reset Lua locals" : "Load scripts from disk");
        if (!scripts.LastError().empty())
        {
            ImGui::TextColored(ImVec4(1, 0.56f, 0.4f, 1), "LAST ERROR");
            ImGui::TextWrapped("%s", scripts.LastError().c_str());
        }
        section("INSTANCES");
        for (size_t i = 0; i < scripts.Count(); ++i)
            ImGui::TextWrapped("%s", scripts.InstanceName(i).c_str());
        if (!running) ImGui::TextDisabled("No scripts loaded");
        ImGui::Spacing();
        ImGui::TextDisabled("src/scripts/scripts.txt");
        return action;
    }

    void settingsPanel()
    {
        section("DISPLAY");
        if (ImGui::Checkbox("VSync", &settings.vsync)) Engine::EnableVsync(settings.vsync);
        bool fullscreen = WindowSystem::Fullscreen();
        if (ImGui::GetContentRegionAvail().x >= 210) ImGui::SameLine(120);
        if (ImGui::Checkbox("Fullscreen", &fullscreen)) WindowSystem::SetFullscreen(fullscreen);
        section("RENDERING");
        bool changed = ImGui::Checkbox("Wireframe", &settings.wireframe);
        changed |= ImGui::Checkbox("Depth test", &settings.depth);
        changed |= ImGui::Checkbox("Back-face culling", &settings.cull);
        ImGui::TextUnformatted("Background");
        ImGui::SetNextItemWidth(-1);
        ImGui::ColorEdit3("##background", &settings.background.x);
        ImGui::Spacing();
        if (ImGui::Button("Restore defaults", ImVec2(-1, 0)))
        {
            settings = Settings{};
            WindowSystem::SetFullscreen(false);
            Engine::EnableVsync(settings.vsync);
            changed = true;
        }
        if (changed) applySettings();
    }
}

ImVec4 GuiDrawer::particlePosition = ImVec4(0.0f, 0.0f, -1.0f, 0.0f);
ImVec4 GuiDrawer::particleColorBirth = ImVec4(1.0f, 1.0f, 0.0f, 1.0f);
ImVec4 GuiDrawer::particleColorDeath = ImVec4(1.0f, 0.0f, 0.0f, 1.0f);
ImVec4 GuiDrawer::particleSpeed = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
float GuiDrawer::particleScaleBirth = 0.5f;
float GuiDrawer::particleScaleDeath = 0.0f;
float GuiDrawer::particleLifeTime = 1.0f;

void GuiDrawer::Init()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    auto& style = ImGui::GetStyle();
    style.WindowPadding = ImVec2(14, 12);
    style.ItemSpacing = ImVec2(8, 7);
    style.FramePadding = ImVec2(6, 5);
    style.FrameRounding = 4;
    style.WindowRounding = 8;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.055f, 0.08f, 0.12f, 0.97f);
    style.Colors[ImGuiCol_Border] = ImVec4(0.19f, 0.26f, 0.32f, 1);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.12f, 0.17f, 0.23f, 1);
    style.Colors[ImGuiCol_Button] = ImVec4(0.14f, 0.21f, 0.28f, 1);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.11f, 0.44f, 0.42f, 1);
    style.Colors[ImGuiCol_ButtonActive] = selected;
    style.Colors[ImGuiCol_CheckMark] = style.Colors[ImGuiCol_SliderGrab] = accent;
    ImGui_ImplGlfw_InitForOpenGL(WindowSystem::Native(), false);
    WindowSystem::UiCallbacks ui;
    ui.key = ImGui_ImplGlfw_KeyCallback;
    ui.button = ImGui_ImplGlfw_MouseButtonCallback;
    ui.scroll = ImGui_ImplGlfw_ScrollCallback;
    ui.character = ImGui_ImplGlfw_CharCallback;
    ui.focus = ImGui_ImplGlfw_WindowFocusCallback;
    ui.enter = ImGui_ImplGlfw_CursorEnterCallback;
    ui.monitor = ImGui_ImplGlfw_MonitorCallback;
    WindowSystem::SetUiCallbacks(ui);
    ImGui_ImplOpenGL3_Init("#version 330 core");
    active = Panel::Particles;
    photo = hideHud = false;
    settings = Settings{};
    Engine::EnableVsync(settings.vsync);
    applySettings();
}

bool GuiDrawer::PhotoMode()
{
    return photo;
}

void GuiDrawer::ClearScene()
{
    const auto& c = settings.background;
    glClearColor(c.x, c.y, c.z, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void GuiDrawer::End()
{
    WindowSystem::SetUiCallbacks({});
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void GuiDrawer::ParticlePanel()
{
    section("EMITTER");
    ImGui::TextDisabled("Hold P to emit particles");
    ImGui::PushItemWidth(-1);
    ImGui::TextUnformatted("Position   X / Y / Z");
    ImGui::DragFloat3("##position", &particlePosition.x, 0.05f, -1000, 1000, "%.2f");
    ImGui::TextUnformatted("Velocity   X / Y / Z");
    ImGui::SliderFloat3("##velocity", &particleSpeed.x, -10, 10, "%.2f");
    ImGui::TextUnformatted("Lifetime");
    ImGui::SliderFloat("##life", &particleLifeTime, 0.1f, 10, "%.2f s", ImGuiSliderFlags_AlwaysClamp);

    section("APPEARANCE");
    ImGui::TextUnformatted("Birth color");
    ImGui::ColorEdit3("##birth", &particleColorBirth.x);
    ImGui::TextUnformatted("Death color");
    ImGui::ColorEdit3("##death", &particleColorDeath.x);
    ImGui::TextUnformatted("Scale");
    ImGui::SliderFloat("##start", &particleScaleBirth, 0, 10, "Birth   %.2f");
    ImGui::SliderFloat("##end", &particleScaleDeath, 0, 10, "Death   %.2f");
    ImGui::PopItemWidth();
}

ScriptingSystem::Command GuiDrawer::BuildHud(const ScriptingSystem* scripts, const InputSnapshot& input, HierarchyPanel* hierarchy, ProjectPanel* project)
{
    Command action = Command::Idle;
    if (hierarchy)
    {
        hierarchy->project = project;
        hierarchy->assetParent.reset();
    }
    const auto* payload = ImGui::GetDragDropPayload();
    const int escapeKey = ImGui::GetKeyIndex(ImGuiKey_Escape);
    if (payload && payload->IsDataType("PINGU_OBJ") &&
        (!input.focused || (escapeKey >= 0 && ImGui::IsKeyPressed(escapeKey, false))))
    {
        // Also release the source, so a held mouse button cannot restart the drag.
        ImGui::ClearDragDrop();
        ImGui::ClearActiveID();
    }
    const auto& io = ImGui::GetIO();
    const float width = io.DisplaySize.x;
    if (width <= 0 || io.DisplaySize.y <= 0) return action;

    if (project && project->scene.closing)
    {
        auto& store = project->scene;
        if (!ImGui::IsPopupOpen("Unsaved changes")) ImGui::OpenPopup("Unsaved changes");
        if (ImGui::BeginPopupModal("Unsaved changes", nullptr,
            ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove))
        {
            ImGui::TextUnformatted("Save the scene before closing?");
            if (!store.error.empty())
            {
                ImGui::PushTextWrapPos(340);
                ImGui::TextUnformatted(store.error.c_str());
                ImGui::PopTextWrapPos();
            }
            const bool save = ImGui::Button("Save & Close");
            ImGui::SameLine();
            const bool discard = ImGui::Button("Don't Save & Close");
            ImGui::SameLine();
            const bool cancel = ImGui::Button("Cancel");
            store.requested = !discard && !cancel && (save || input.saveScene);
            if (discard || cancel)
            {
                store.discardAndClose = discard;
                store.closing = false;
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
        return action;
    }
    if (project && project->scene.Dirty() && !hideHud)
        ImGui::GetForegroundDrawList()->AddText({width - 14, 6}, IM_COL32(255, 201, 88, 255), "*");

    if (photo && input.Pressed("toggleHud")) hideHud = !hideHud;
    if (photo && input.Pressed("exitPhoto")) photo = hideHud = false;
    if (hideHud) return action;

    constexpr float barHeight = 38;
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(width, barHeight));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 6));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
    if (ImGui::Begin("##PinguBar", nullptr, fixed | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoScrollWithMouse))
    {
        if (photo)
        {
            if (ImGui::Button("Exit Photo", ImVec2(104, 26))) photo = false;
            if (width >= 238)
            {
                ImGui::SameLine();
                if (ImGui::Button("Hide HUD  F10", ImVec2(108, 26))) hideHud = true;
            }
            if (width >= 500)
            {
                ImGui::SameLine();
                ImGui::TextColored(accent, "WORLD PAUSED");
            }
        }
        else
        {
            const bool brand = width >= (project ? 748 : 640);
            if (brand)
            {
                ImGui::AlignTextToFramePadding();
                ImGui::TextColored(accent, "PINGU");
                ImGui::SameLine(70);
            }
            const float saveWidth = (std::min)(66.f, width * .09f);
            const float reserve = (brand ? 118.f : 56.f) + (project ? saveWidth + 8 : 0);
            const float buttonWidth = (std::min)(104.f, (std::max)(1.f, (width - reserve) / (project ? 6 : 5)));
            tab("Particles", Panel::Particles, buttonWidth);
            ImGui::SameLine();
            tab("Settings", Panel::Settings, buttonWidth);
            ImGui::SameLine();
            tab("Lua", Panel::Lua, buttonWidth);
            ImGui::SameLine();
            if (ImGui::Button(width < 400 ? "Photo" : "Photo Mode", ImVec2(buttonWidth, 26)))
                photo = true;
            ImGui::SameLine();
            tab(width < 400 ? "Tree" : "Hierarchy", Panel::Hierarchy, buttonWidth);
            if (project)
            {
                ImGui::SameLine();
                const bool current = project->open;
                if (current) ImGui::PushStyleColor(ImGuiCol_Button, selected);
                if (ImGui::Button("Project", {buttonWidth, 26})) project->Toggle();
                if (current) ImGui::PopStyleColor();
                ImGui::SameLine();
                auto& store = project->scene;
                const bool failed = !store.error.empty();
                const bool warning = !store.warning.empty();
                if (failed || warning) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1,.65f,.38f,1));
                const char* title = failed ? "Error" : store.Dirty() ? "Save *" : warning ? "Save !" : "Save";
                if (ImGui::Button(title, {saveWidth, 26}) || input.saveScene) store.requested = true;
                if (failed || warning) ImGui::PopStyleColor();
                if (ImGui::IsItemHovered())
                {
                    ImGui::BeginTooltip();
                    ImGui::TextUnformatted("Save scene   Ctrl+S");
                    ImGui::TextUnformatted(store.Path().u8string().c_str());
                    if (store.Dirty()) ImGui::TextUnformatted("Unsaved changes");
                    if (failed) ImGui::TextUnformatted(store.error.c_str());
                    if (warning) ImGui::TextUnformatted(store.warning.c_str());
                    ImGui::EndTooltip();
                }
            }
        }
        if (width >= (project ? 1010 : 825))
        {
            ImGui::SameLine(width - 175);
            ImGui::TextDisabled("%d x %d   %.0f FPS", Engine::resX, Engine::resY, io.Framerate);
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(2);

    float available = io.DisplaySize.y - barHeight - 16;
    if (project && project->open && !photo && !hideHud && available >= 100 && width >= 100)
    {
        const float projectHeight = std::floor((std::min)(230.f, (std::max)(100.f, available * .34f)));
        ImGui::SetNextWindowPos({8, io.DisplaySize.y - projectHeight - 8});
        ImGui::SetNextWindowSize({width - 16, projectHeight});
        if (ImGui::Begin("##Project", nullptr, fixed)) project->Draw(input);
        ImGui::End();
        available -= projectHeight + 8;
    }
    if (hideHud || (!photo && active == Panel::None) || available < 32 || width < 48) return action;
    const bool tree = !photo && active == Panel::Hierarchy;
    if (!tree && hierarchy) hierarchy->CancelDrag();
    constexpr float inspectorWidth = 344.f;
    constexpr float treeWidth = 386.f;
    const bool stacked = width < treeWidth + inspectorWidth + 24.f;
    const bool lua = active == Panel::Lua;
    const bool particles = active == Panel::Particles;
    const char* name = tree ? "##Hierarchy" : photo ? "##PhotoMode" : particles ? "##Emitter" : lua ? "##Lua" : "##Settings";
    const float height = tree ? 580.f : photo ? 340.f : particles ? 456.f : lua ? 400.f : 316.f;
    ImGui::SetNextWindowPos(ImVec2(8, barHeight + 8));
    ImGui::SetNextWindowSize(ImVec2((std::min)(tree ? treeWidth : 320.f, width - 16),
        (std::min)(available, height)));
    if (ImGui::Begin(name, nullptr, fixed))
    {
        if (photo) photoPanel();
        else if (tree)
        {
            if (hierarchy) hierarchy->Draw(stacked);
            else ImGui::TextDisabled("Scene unavailable");
        }
        else if (particles) ParticlePanel();
        else if (!lua) settingsPanel();
        else if (scripts) action = luaPanel(*scripts);
        else ImGui::TextDisabled("Lua unavailable");
    }
    ImGui::End();
    if (tree && hierarchy && !stacked && hierarchy->HasSelection())
    {
        ImGui::SetNextWindowPos({width - inspectorWidth - 8, barHeight + 8});
        ImGui::SetNextWindowSize({inspectorWidth, (std::min)(available, height)});
        if (ImGui::Begin("##Inspector", nullptr, fixed)) hierarchy->Inspector();
        ImGui::End();
    }
    return action;
}

ScriptingSystem::Command GuiDrawer::Draw(const ScriptingSystem* scripts, const InputSnapshot& input, HierarchyPanel* hierarchy, ProjectPanel* project)
{
    BeginFrame();
    const auto action = BuildHud(scripts, input, hierarchy, project);
    EndFrame();
    return action;
}

void GuiDrawer::ShowHierarchy()
{
    active = Panel::Hierarchy;
}

void GuiDrawer::BeginFrame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void GuiDrawer::EndFrame()
{
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}
