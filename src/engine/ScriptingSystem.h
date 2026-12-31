#pragma once

#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <vector>

class ScriptingSystem
{
public:
    struct Frame
    {
        glm::vec3 camera{0.0f};
        double delta = 0, elapsed = 0;
        int width = 0, height = 0;
    };

    ScriptingSystem();
    ~ScriptingSystem();
    ScriptingSystem(const ScriptingSystem&) = delete;
    ScriptingSystem& operator=(const ScriptingSystem&) = delete;

    bool Load(const std::string& path, Frame& frame);
    bool Update(Frame& frame);
    bool End(Frame& frame);
    const std::string& Error() const { return error; }

private:
    struct Script;
    std::vector<std::unique_ptr<Script>> scripts;
    std::string error;
};
