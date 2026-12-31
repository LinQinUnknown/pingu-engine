#pragma once

#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <vector>

struct InputSnapshot;
struct lua_State;

class ScriptingSystem
{
public:
    struct Entity
    {
        glm::vec3 position{0}, rotation{0}, scale{1}, color{1};
        bool visible = true, alive = true;
    };
    struct Frame
    {
        glm::vec3 camera{0.0f};
        double delta = 0, elapsed = 0;
        int width = 0, height = 0;
        std::vector<Entity> meshes, models, lights, groups;
        glm::vec3 ambient{0.2f}, diffuse{1, 0.5f, 0.31f}, specular{0.5f};
        float shininess = 32;
        int emit = 0;
        std::shared_ptr<const InputSnapshot> input;
    };

    ScriptingSystem();
    ~ScriptingSystem();
    ScriptingSystem(const ScriptingSystem&) = delete;
    ScriptingSystem& operator=(const ScriptingSystem&) = delete;

    using Function = int (*)(lua_State*);
    // Register before loading. Native bindings access the current staged frame.
    bool Register(const std::string& name, Function fn);
    static Frame& Context(lua_State* state);
    struct Attachment
    {
        std::string file, kind, id;
        int index;
    };
    static bool ValidFilename(const std::string& file);
    bool Load(const std::string& path, Frame& frame, const std::string& kind = {}, int index = 0, const std::string& id = {});
    bool Reload(const std::string& manifest, Frame& frame,
                 const std::vector<Attachment>& attachments = {});
    enum class Command { Idle, Reload, Pause, Resume, Step, Stop };
    bool Control(Command command, const std::string& manifest, Frame& frame,
                 const std::vector<Attachment>& attachments = {});
    bool Paused() const { return paused; }
    size_t Count() const { return scripts.size(); }
    std::string InstanceName(size_t index) const;
    const std::string& LastError() const { return lastError; }
    bool Update(Frame& frame);
    void Detach(const std::string& kind, int index, Frame& frame);
    bool End(Frame& frame);
    const std::string& Error() const { return error; }

private:
    struct Binding { std::string name; Function fn; };
    std::vector<Binding> bindings;
    struct Script;
    std::vector<std::unique_ptr<Script>> scripts;
    bool paused = false;
    bool step = false;
    std::string error, lastError;
};
