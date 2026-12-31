#include "ScriptingSystem.h"
#ifdef _WIN32
// Match the linked vcpkg Lua ABI, including pseudo-indices for C closures.
extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}
#else
#include <lua/lua.hpp>
#endif
#include <cmath>
#include <limits>

namespace
{
    using Frame = ScriptingSystem::Frame;

    Frame& current(lua_State* L)
    {
        return *static_cast<Frame*>(lua_touserdata(L, lua_upvalueindex(1)));
    }

    int camera(lua_State* L)
    {
        const auto& p = current(L).camera;
        lua_pushnumber(L, p.x);
        lua_pushnumber(L, p.y);
        lua_pushnumber(L, p.z);
        return 3;
    }

    int setCamera(lua_State* L)
    {
        float xyz[3];
        for (int i = 0; i < 3; ++i)
        {
            luaL_checktype(L, i + 1, LUA_TNUMBER);
            const auto v = lua_tonumber(L, i + 1);
            if (!std::isfinite(v) || std::abs(v) > (std::numeric_limits<float>::max)())
                return luaL_error(L, "expected finite camera coordinates");
            xyz[i] = static_cast<float>(v);
        }
        current(L).camera = glm::vec3(xyz[0], xyz[1], xyz[2]);
        return 0;
    }

    int resolution(lua_State* L)
    {
        lua_pushinteger(L, current(L).width);
        lua_pushinteger(L, current(L).height);
        return 2;
    }

    int timeSeconds(lua_State* L)
    {
        lua_pushnumber(L, current(L).elapsed);
        return 1;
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
            {"resolution", resolution}, {"time", timeSeconds}, {nullptr, nullptr}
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
    Frame snapshot;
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
        frame.camera = snapshot.camera;
        return true;
    }
};

ScriptingSystem::ScriptingSystem() = default;
ScriptingSystem::~ScriptingSystem() = default;

bool ScriptingSystem::Load(const std::string& path, Frame& frame)
{
    error.clear();
    for (const auto& script : scripts)
        if (script->path == path)
        {
            error = path + ": already loaded";
            return false;
        }

    auto script = std::make_unique<Script>();
    script->path = path;
    if (!script->run(Script::Phase::Start, frame, error)) return false;
    scripts.push_back(std::move(script));
    return true;
}

bool ScriptingSystem::Update(Frame& frame)
{
    error.clear();
    for (auto it = scripts.begin(); it != scripts.end(); )
    {
        if ((*it)->run(Script::Phase::Tick, frame, error)) ++it;
        else it = scripts.erase(it);
    }
    return error.empty();
}

bool ScriptingSystem::End(Frame& frame)
{
    error.clear();
    for (auto it = scripts.rbegin(); it != scripts.rend(); ++it)
        (*it)->run(Script::Phase::Stop, frame, error);
    scripts.clear();
    return error.empty();
}
