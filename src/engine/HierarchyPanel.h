#pragma once
#include "XMLParser.h"
#include <set>

class ProjectPanel;

class HierarchyPanel
{
public:
    ProjectPanel* project = nullptr;
    explicit HierarchyPanel(const XmlParser& scene) : scene(scene) {}
    void Draw(bool stacked = false);
    bool HasSelection() const;
    void Inspector();
    void CancelDrag();
    void Reveal(const std::string& id);
    std::optional<std::string> assetParent;
    bool Dragging() const { return !drag.empty(); }
    std::optional<SceneEdit> pending;
    std::string error;
private:
    friend struct RegressionAccess;
    const XmlParser& scene;
    size_t generation = 0;
    std::string selection, pressed, drag, deleting;
    std::set<std::string> collapsed;
    bool cancelled = false, scrollToSelection = false;
    void Row(const GameObject& node, int depth);
    void Target(const std::string& id);
};
