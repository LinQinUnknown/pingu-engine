#include "ProjectFiles.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <utility>

namespace fs = std::filesystem;

ProjectFiles::Path ProjectFiles::DefaultRoot()
{
#ifdef _WIN32
    const auto* home = _wgetenv(L"USERPROFILE");
#else
    const auto* home = std::getenv("HOME");
#endif
    if (!home || !*home) return {};
    return Path(home) / "PinguProjects" / "Default" / "Assets";
}

ProjectFiles::ProjectFiles(Path location) : root(std::move(location)) {}

AssetKind ProjectFiles::Kind(const Path& path)
{
    auto ext = path.extension().u8string();
    for (auto& ch : ext) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (ext == ".obj") return AssetKind::Geometry;
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" ||
        ext == ".tga" || ext == ".ppm" || ext == ".pgm") return AssetKind::Image;
    return AssetKind::Other;
}

std::vector<ProjectFiles::Entry> ProjectFiles::List(const Path& directory, std::string& error)
{
    error.clear();
    std::vector<Entry> items;
    std::error_code ec;
    for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec))
    {
        std::error_code ignored;
        const auto info = it->symlink_status(ignored);
        if (fs::is_regular_file(info) || fs::is_directory(info))
            items.push_back({it->path(), fs::is_directory(info)});
    }
    if (ec) error = ec.message();
    std::sort(items.begin(), items.end(), [](const Entry& a, const Entry& b) {
        return a.folder != b.folder ? a.folder : a.path < b.path;
    });
    return items;
}

bool ProjectFiles::Inside(const Path& relative, std::string& error) const
{
    error = "Choose a location inside Assets.";
    if (root.empty() || relative.has_root_path()) return false;
    std::error_code ec;
    auto current = root;
    for (const auto& part : relative)
    {
        if (part == ".." || part == "." || part.empty() || part.u8string().find(':') != std::string::npos)
            return false;
        current /= part;
        if (fs::is_symlink(fs::symlink_status(current, ec)) || ec) return false;
    }
    const auto base = fs::canonical(root, ec);
    if (ec) return false;
    const auto destination = fs::canonical(current, ec);
    if (ec || std::mismatch(base.begin(), base.end(), destination.begin(), destination.end()).first != base.end())
        return false;
    error.clear();
    return true;
}

bool ProjectFiles::Open(const Path& relative)
{
    std::error_code ec;
    if (root.empty()) { status = "Home directory unavailable."; return false; }
    fs::create_directories(root, ec);
    if (ec) { status = ec.message(); return false; }
    if (!Inside(relative, status)) return false;
    auto next = List(root / relative, status);
    if (!status.empty()) return false;
    folder = relative;
    entries = std::move(next);
    return true;
}

bool ProjectFiles::CreateFolder(const std::string& name)
{
    if (name.empty() || name == "." || name == ".." || name.back() == ' ' || name.back() == '.' ||
        name.find_first_of("\\/:*?\"<>|") != std::string::npos)
    {
        status = "Enter one valid folder name.";
        return false;
    }
    if (!Inside(folder, status)) return false;
    std::error_code ec;
    if (!fs::create_directory(root / folder / fs::u8path(name), ec))
    {
        status = ec ? ec.message() : "Folder already exists.";
        return false;
    }
    return Open(folder);
}

bool ProjectFiles::Import(const Path& source)
{
    if (!Inside(folder, status)) return false;
    std::error_code ec;
    if (!fs::is_regular_file(fs::symlink_status(source, ec)) || ec ||
        source.filename().u8string().find(':') != std::string::npos)
    {
        status = "Choose a regular file.";
        return false;
    }
    const auto destination = root / folder / source.filename();
    if (!fs::copy_file(source, destination, fs::copy_options::none, ec))
    {
        status = source.filename().u8string() + " - " + ec.message();
        return false;
    }
    return Open(folder);
}

bool ProjectFiles::Resolve(const Path& relative, Path& file, std::string& error) const
{
    if (relative.empty() || !Inside(relative, error)) return false;
    std::error_code ec;
    file = root / relative;
    if (!fs::is_regular_file(file, ec))
    {
        error = "Asset no longer available.";
        return false;
    }
    return true;
}
