#pragma once
#include "ProjectFiles.h"
#include "SceneStore.h"
#include "InputManager.h"
#include <array>

class ProjectPanel
{
public:
    explicit ProjectPanel(const ProjectFiles::Path& root = ProjectFiles::DefaultRoot()) : files(root) {}
    ProjectFiles files;
    SceneStore scene;
    bool open = false;
    void Toggle();
    void SaveButton();
    void Draw(const InputSnapshot& input);
private:
    void Browse(const ProjectFiles::Path& directory);
    void Picker();
    std::array<char, 256> folderName{}, search{};
    std::array<char, 4096> location{};
    std::vector<ProjectFiles::Entry> sources;
    ProjectFiles::Path directory, selected;
    std::string pickerError;
};
