#pragma once
#include "ProjectFiles.h"
#include <optional>

class XmlParser;

class SceneStore
{
public:
    bool Open(XmlParser& scene, const ProjectFiles& files, unsigned firstTexture);
    void Changed(double now);
    void Update(const XmlParser& scene, double now);
    bool Save(const XmlParser& scene);
    bool Dirty() const { return dirty; }
    const ProjectFiles::Path& Path() const { return path; }
    bool requested = false;
    std::string error, warning;
private:
    ProjectFiles::Path path;
    std::optional<std::string> original;
    bool dirty = false, blocked = false;
    double deadline = 0;
};
