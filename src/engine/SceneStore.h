#pragma once
#include "XMLParser.h"
#include <optional>

class SceneStore
{
public:
    bool Open(XmlParser& scene, const ProjectFiles& files, unsigned firstTexture);
    void Changed(const XmlParser& scene);
    bool Update(const XmlParser& scene);
    static bool Same(const GameObject& a, const GameObject& b);
    bool Save(const XmlParser& scene);
    bool Dirty() const { return dirty; }
    const ProjectFiles::Path& Path() const { return path; }
    bool requested = false, closing = false, discardAndClose = false;
    std::string error, warning;
private:
    ProjectFiles::Path path;
    std::optional<std::string> original;
    bool dirty = false, blocked = false;
    std::vector<GameObject> baseline;
};
