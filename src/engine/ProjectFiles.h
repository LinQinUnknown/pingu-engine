#pragma once
#include <filesystem>
#include <string>
#include <vector>

enum class AssetKind { Other, Image, Geometry };

class ProjectFiles
{
public:
    using Path = std::filesystem::path;
    struct Entry { Path path; bool folder; };
    static Path DefaultRoot();
    static AssetKind Kind(const Path& path);
    static std::vector<Entry> List(const Path& directory, std::string& error);

    explicit ProjectFiles(Path root = DefaultRoot());
    const Path& Root() const { return root; }
    const Path& Folder() const { return folder; }
    bool Open(const Path& relative);
    bool CreateFolder(const std::string& name);
    bool Import(const Path& source);
    bool Resolve(const Path& relative, Path& file, std::string& error) const;

    std::vector<Entry> entries;
    std::string status;
private:
    Path root, folder;
    bool Inside(const Path& relative, std::string& error) const;
};
