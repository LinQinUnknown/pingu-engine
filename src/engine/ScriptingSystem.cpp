#include "ScriptingSystem.h"
#include "LuaApi.h"
#include <utility>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cmath>
#include <limits>

ScriptingSystem::Frame& ScriptingSystem::Context(lua_State* L)
{
    return *static_cast<Frame*>(lua_touserdata(L, lua_upvalueindex(1)));
}

namespace
{
    using Frame = ScriptingSystem::Frame;

    int camera(lua_State* L)
    {
        const auto& p = ScriptingSystem::Context(L).camera;
        lua_pushnumber(L, p.x);
        lua_pushnumber(L, p.y);
        lua_pushnumber(L, p.z);
        return 3;
    }

    float number(lua_State* L, int index)
    {
        luaL_checktype(L, index, LUA_TNUMBER);
        const auto v = lua_tonumber(L, index);
        if (!std::isfinite(v) || std::abs(v) > (std::numeric_limits<float>::max)())
            luaL_error(L, "expected a finite float");
        return static_cast<float>(v);
    }

    glm::vec3 vectorArg(lua_State* L, int first)
    {
        return {number(L, first), number(L, first + 1), number(L, first + 2)};
    }

    int setCamera(lua_State* L)
    {
        ScriptingSystem::Context(L).camera = vectorArg(L, 1);
        return 0;
    }

    int resolution(lua_State* L)
    {
        lua_pushinteger(L, ScriptingSystem::Context(L).width);
        lua_pushinteger(L, ScriptingSystem::Context(L).height);
        return 2;
    }

    int timeSeconds(lua_State* L)
    {
        lua_pushnumber(L, ScriptingSystem::Context(L).elapsed);
        return 1;
    }

    using Entity = ScriptingSystem::Entity;

    const std::vector<Entity>* targetsFor(const Frame& frame, const std::string& kind)
    {
        if (kind == "mesh") return &frame.meshes;
        if (kind == "model") return &frame.models;
        if (kind == "light") return &frame.lights;
        if (kind == "group") return &frame.groups;
        return nullptr;
    }

    std::vector<Entity>& group(lua_State* L)
    {
        auto& frame = ScriptingSystem::Context(L);
        static const char* const kinds[] = {"mesh", "model", "light", "group", nullptr};
        switch (luaL_checkoption(L, 1, nullptr, kinds))
        {
        case 0: return frame.meshes;
        case 1: return frame.models;
        case 2: return frame.lights;
        default: return frame.groups;
        }
    }

    int count(lua_State* L)
    {
        lua_pushinteger(L, static_cast<lua_Integer>(group(L).size()));
        return 1;
    }

    int exists(lua_State* L)
    {
        const auto& objects = group(L);
        const auto index = luaL_checkinteger(L, 2);
        lua_pushboolean(L, index > 0 && static_cast<size_t>(index) <= objects.size() &&
                           objects[static_cast<size_t>(index - 1)].alive);
        return 1;
    }

    int property(lua_State* L, bool write)
    {
        auto& objects = group(L);
        const auto index = luaL_checkinteger(L, 2);
        if (index < 1 || static_cast<size_t>(index) > objects.size())
            return luaL_error(L, "scene index out of range");
        auto& item = objects[static_cast<size_t>(index - 1)];
        if (!item.alive) return luaL_error(L, "scene object has been deleted");
        static const char* const fields[] = {"position", "rotation", "scale", "color", "visible", nullptr};
        const int field = luaL_checkoption(L, 3, nullptr, fields);
        if (field == 4)
        {
            if (write)
            {
                luaL_checktype(L, 4, LUA_TBOOLEAN);
                item.visible = lua_toboolean(L, 4) != 0;
                return 0;
            }
            lua_pushboolean(L, item.visible);
            return 1;
        }
        glm::vec3* values[] = {&item.position, &item.rotation, &item.scale, &item.color};
        auto& v = *values[field];
        if (write)
        {
            v = vectorArg(L, 4);
            return 0;
        }
        lua_pushnumber(L, v.x);
        lua_pushnumber(L, v.y);
        lua_pushnumber(L, v.z);
        return 3;
    }

    int get(lua_State* L) { return property(L, false); }
    int set(lua_State* L) { return property(L, true); }

    int material(lua_State* L)
    {
        auto& frame = ScriptingSystem::Context(L);
        static const char* const fields[] = {"ambient", "diffuse", "specular", "shininess", nullptr};
        const int field = luaL_checkoption(L, 1, nullptr, fields);
        if (field == 3)
        {
            if (lua_gettop(L) > 1)
            {
                const float value = number(L, 2);
                if (value <= 0) return luaL_error(L, "shininess must be positive");
                frame.shininess = value;
            }
            lua_pushnumber(L, frame.shininess);
            return 1;
        }
        glm::vec3* values[] = {&frame.ambient, &frame.diffuse, &frame.specular};
        auto& v = *values[field];
        if (lua_gettop(L) > 1) v = vectorArg(L, 2);
        lua_pushnumber(L, v.x);
        lua_pushnumber(L, v.y);
        lua_pushnumber(L, v.z);
        return 3;
    }

    int emitParticles(lua_State* L)
    {
        auto& frame = ScriptingSystem::Context(L);
        const auto n = luaL_checkinteger(L, 1);
        if (n < 0 || n > 1000 - frame.emit) return luaL_error(L, "particle budget exceeded");
        frame.emit += static_cast<int>(n);
        return 0;
    }

    void bind(lua_State* L, Frame* frame)
    {
        luaL_requiref(L, "_G", luaopen_base, 1);
        lua_pop(L, 1);
        for (const char* name : {"dofile", "loadfile", "load"})
        {
            lua_pushnil(L);
            lua_setglobal(L, name);
        }
        luaL_requiref(L, "math", luaopen_math, 1);
        lua_pop(L, 1);
        luaL_requiref(L, "string", luaopen_string, 1);
        lua_pop(L, 1);
        luaL_requiref(L, "table", luaopen_table, 1);
        lua_pop(L, 1);

        static const luaL_Reg api[] = {
            {"camera", camera}, {"setCamera", setCamera},
            {"resolution", resolution}, {"time", timeSeconds},
            {"count", count}, {"exists", exists}, {"get", get}, {"set", set},
            {"material", material}, {"emit", emitParticles}, {nullptr, nullptr}
        };
        lua_newtable(L);
        lua_pushlightuserdata(L, frame);
        luaL_setfuncs(L, api, 1);
        lua_setglobal(L, "engine");
    }
}

struct ScriptingSystem::Script
{
    std::string path;
    std::string kind, id;
    int index = 0;
    Frame snapshot;
    std::vector<Binding> bindings;
    // The address captured by Lua stays stable until after lua_close.
    std::unique_ptr<lua_State, decltype(&lua_close)> state{luaL_newstate(), lua_close};
    enum class Phase { Start, Tick, Stop };
    Phase phase = Phase::Start;

    // Run lookups, library setup, chunk execution and callbacks inside pcall.
    // Lua can longjmp on errors. Keep this boundary free of RAII locals.
    static int dispatch(lua_State* L)
    {
        auto& self = *static_cast<Script*>(lua_touserdata(L, 1));
        if (self.phase == Phase::Start)
        {
            bind(L, &self.snapshot);
            lua_getglobal(L, "engine");
            for (const auto& entry : self.bindings)
            {
                lua_pushlightuserdata(L, &self.snapshot);
                lua_pushcclosure(L, entry.fn, 1);
                lua_setfield(L, -2, entry.name.c_str());
            }
            lua_pop(L, 1);
            if (!self.kind.empty())
            {
                lua_newtable(L);
                lua_pushstring(L, self.kind.c_str());
                lua_setfield(L, -2, "kind");
                lua_pushinteger(L, self.index);
                lua_setfield(L, -2, "index");
                if (!self.id.empty())
                {
                    lua_pushstring(L, self.id.c_str());
                    lua_setfield(L, -2, "id");
                }
                lua_setglobal(L, "self");
            }
            if (luaL_loadfilex(L, self.path.c_str(), "t") != LUA_OK)
                return lua_error(L);
            lua_call(L, 0, 0);
            if (lua_getglobal(L, "Update") != LUA_TFUNCTION)
                return luaL_error(L, "missing required function Update");
            lua_pop(L, 1);
        }

        const char* name = self.phase == Phase::Start ? "Init" :
                           self.phase == Phase::Tick ? "Update" : "End";
        const int type = lua_getglobal(L, name);
        if (type == LUA_TNIL && self.phase != Phase::Tick) return 0;
        if (type != LUA_TFUNCTION) return luaL_error(L, "%s must be a function", name);
        const bool tick = self.phase == Phase::Tick;
        if (tick) lua_pushnumber(L, self.snapshot.delta);
        lua_call(L, tick ? 1 : 0, 1);
        if (!lua_isnil(L, -1) && lua_type(L, -1) != LUA_TNUMBER)
            return luaL_error(L, "%s must return nil or a number", name);
        return 0;
    }

    bool run(Phase next, Frame& frame, std::string& error)
    {
        phase = next;
        snapshot = frame;
        auto* L = state.get();
        if (!L)
        {
            error = path + ": cannot allocate Lua state";
            return false;
        }
        lua_pushcfunction(L, dispatch);
        lua_pushlightuserdata(L, this);
        if (lua_pcall(L, 1, 0, 0) != LUA_OK)
        {
            const char* detail = lua_type(L, -1) == LUA_TSTRING ? lua_tostring(L, -1) : "Lua error (non-string)";
            const char* where = next == Phase::Start ? "load/Init" : next == Phase::Tick ? "Update" : "End";
            if (!error.empty()) error += "\n";
            error += path + " [" + where + "] " + detail;
            lua_pop(L, 1);
            return false;
        }
        using std::swap;
        swap(frame, snapshot);
        return true;
    }
};

ScriptingSystem::ScriptingSystem() = default;
ScriptingSystem::~ScriptingSystem() = default;

bool ScriptingSystem::Register(const std::string& name, Function fn)
{
    if (!scripts.empty() || !fn || name.empty() || name.find('\0') != std::string::npos) return false;
    for (const char* reserved : {"camera", "setCamera", "time", "resolution", "count", "exists", "get", "set", "material", "emit"})
        if (name == reserved) return false;
    for (const auto& entry : bindings)
        if (entry.name == name) return false;
    bindings.push_back({name, fn});
    return true;
}

bool ScriptingSystem::Load(const std::string& path, Frame& frame, const std::string& kind, int index, const std::string& id)
{
    error.clear();
    const auto* targets = targetsFor(frame, kind);
    if (kind.empty() ? index != 0 : (!targets || index < 1 || static_cast<size_t>(index) > targets->size() ||
                                     !targets->at(static_cast<size_t>(index - 1)).alive))
    {
        error = path + ": invalid scene target";
        return false;
    }
    for (const auto& script : scripts)
        if (script->path == path && script->kind == kind && script->index == index)
        {
            error = path + ": already loaded";
            return false;
        }

    auto script = std::make_unique<Script>();
    script->path = path;
    script->kind = kind;
    script->id = id;
    script->index = index;
    script->bindings = bindings;
    if (!script->run(Script::Phase::Start, frame, error)) return false;
    scripts.push_back(std::move(script));
    return true;
}

bool ScriptingSystem::ValidFilename(const std::string& file)
{
    return file.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.") == std::string::npos &&
           std::filesystem::path(file).extension() == ".lua";
}

bool ScriptingSystem::Reload(const std::string& manifest, Frame& frame,
                             const std::vector<Attachment>& attachments)
{
    std::ifstream input(manifest);
    if (!input)
    {
        error = manifest + ": cannot open manifest";
        return false;
    }

    // Only replace the running instances once all chunks and Init calls succeed.
    ScriptingSystem candidate;
    candidate.bindings = bindings;
    Frame staged = frame;
    const auto directory = std::filesystem::path(manifest).parent_path();
    std::string line;
    int number = 0;
    while (std::getline(input, line))
    {
        ++number;
        std::istringstream row(line.substr(0, line.find('#')));
        std::string file, kind, extra;
        int index = 0;
        if (!(row >> file)) continue;
        const std::string location = manifest + ":" + std::to_string(number) + ": ";
        if (!ValidFilename(file) ||
            ((row >> kind) && (!(row >> index) || (row >> extra))))
        {
            error = location + "expected file.lua [mesh|model|light|group index]";
            return false;
        }
        // A manifest is persistent, while deletion only affects this running scene.
        const auto* targets = targetsFor(staged, kind);
        if (targets && index > 0 && static_cast<size_t>(index) <= targets->size() &&
            !targets->at(static_cast<size_t>(index - 1)).alive) continue;
        if (!candidate.Load((directory / file).string(), staged, kind, index))
        {
            error = location + candidate.Error();
            return false;
        }
    }
    if (input.bad())
    {
        error = manifest + ": read failed";
        return false;
    }

    for (const auto& target : attachments)
    {
        if (!ValidFilename(target.file) ||
            !candidate.Load((directory / target.file).string(), staged, target.kind, target.index, target.id))
        {
            error = target.id + ": " + (candidate.Error().empty() ? "invalid script filename" : candidate.Error());
            return false;
        }
    }

    // Old End callbacks may report errors but cannot overwrite the new scene.
    End(frame);
    scripts.swap(candidate.scripts);
    frame = std::move(staged);
    return true;
}

std::string ScriptingSystem::InstanceName(size_t index) const
{
    const auto& instance = *scripts.at(index);
    const auto file = std::filesystem::path(instance.path).filename().string();
    return file + (instance.kind.empty() ? "  /  global" :
        "  /  " + instance.kind + " " + std::to_string(instance.index));
}

bool ScriptingSystem::Control(Command command, const std::string& manifest, Frame& frame,
                             const std::vector<Attachment>& attachments)
{
    switch (command)
    {
    case Command::Reload:
    {
        const bool wasPaused = paused;
        const bool loaded = Reload(manifest, frame, attachments);
        paused = wasPaused && !scripts.empty();
        lastError = error;
        return loaded && error.empty();
    }
    case Command::Stop:
    {
        const bool stopped = End(frame);
        lastError = error;
        return stopped;
    }
    case Command::Pause: paused = !scripts.empty(); break;
    case Command::Resume: paused = false; break;
    case Command::Step: step = paused; break;
    case Command::Idle: break;
    }
    return true;
}

bool ScriptingSystem::Update(Frame& frame)
{
    error.clear();
    if (paused && !step) return true;
    step = false;
    for (auto it = scripts.begin(); it != scripts.end(); )
    {
        if ((*it)->run(Script::Phase::Tick, frame, error)) ++it;
        else it = scripts.erase(it);
    }
    if (!error.empty()) lastError = error;
    if (scripts.empty()) paused = false;
    return error.empty();
}

void ScriptingSystem::Detach(const std::string& kind, int index, Frame& frame)
{
    for (auto it = scripts.begin(); it != scripts.end(); )
    {
        if ((*it)->kind != kind || (*it)->index != index) { ++it; continue; }
        std::string diagnostic;
        if (!(*it)->run(Script::Phase::Stop, frame, diagnostic)) lastError = diagnostic;
        it = scripts.erase(it);
    }
    if (scripts.empty()) paused = step = false;
    auto& items = kind == "light" ? frame.lights : kind == "model" ? frame.models : frame.groups;
    if (index > 0 && static_cast<size_t>(index) <= items.size()) items[index - 1].alive = false;
}

bool ScriptingSystem::End(Frame& frame)
{
    error.clear();
    for (auto it = scripts.rbegin(); it != scripts.rend(); ++it)
        (*it)->run(Script::Phase::Stop, frame, error);
    paused = step = false;
    scripts.clear();
    return error.empty();
}
