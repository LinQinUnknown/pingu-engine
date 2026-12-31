// The lua case runs from the packaged executable directory.
static void script()
{
    ScriptingSystem scripts;
    ScriptingSystem::Frame f;
    CHECK(scripts.Load("src/scripts/hello.lua", f));
    CHECK(scripts.Update(f));
    CHECK(scripts.End(f));
    CHECK(f.camera == glm::vec3(0));
}

static void luaBindings()
{
    writeFile("move.lua", R"(
        local count = 0
        function Init()
            local w, h = engine.resolution()
            assert(w == 800 and h == 600 and engine.time() == 0)
            engine.setCamera(1, 2, 3)
        end
        function Update(dt)
            count = count + 1
            local w, h = engine.resolution()
            assert(w == 640 and h == 480 and engine.time() == count * dt)
            local x, y, z = engine.camera()
            engine.setCamera(x + dt, y + count, z)
        end
        function End()
            assert(count == 2)
            engine.setCamera(0, 0, 0)
        end
    )");
    ScriptingSystem s;
    ScriptingSystem::Frame f{{0,0,0}, 0, 0, 800, 600};
    CHECK(s.Load("move.lua", f));
    CHECK(f.camera == glm::vec3(1,2,3));
    CHECK(!s.Load("move.lua", f));
    f.width = 640;
    f.height = 480;
    f.delta = f.elapsed = 0.25;
    CHECK(s.Update(f));
    CHECK(f.camera == glm::vec3(1.25f,3,3));
    f.camera.z = 8;
    f.elapsed += f.delta;
    CHECK(s.Update(f));
    CHECK(f.camera == glm::vec3(1.5f,5,8));
    CHECK(s.End(f));
    CHECK(f.camera == glm::vec3(0));
    CHECK(s.End(f));
}

static void luaRecovery()
{
    ScriptingSystem s;
    ScriptingSystem::Frame f;
    CHECK(!s.Load("missing.lua", f));
    CHECK(s.Error().find("missing.lua") != std::string::npos);
    for (const char* source : {"function broken(", "error('chunk')", "function Init() end",
            "function Update() end function Init() error('init') end",
            "function Update() end function Init() return '1' end"})
    {
        writeFile("bad.lua", source);
        CHECK(!s.Load("bad.lua", f));
        CHECK(s.Error().find("bad.lua") != std::string::npos);
    }
    writeFile("bad.lua", "function Update() engine.setCamera(99,0,0) error('boom') end");
    writeFile("other.lua", R"(
        assert(Update == nil)
        function Update()
            local x, y, z = engine.camera()
            engine.setCamera(x + 1, y, z)
        end
    )");
    CHECK(s.Load("bad.lua", f));
    CHECK(s.Load("other.lua", f));
    CHECK(!s.Update(f));
    CHECK(s.Error().find("boom") != std::string::npos);
    CHECK(s.Error().find("Update") != std::string::npos);
    CHECK(f.camera.x == 1);
    CHECK(s.Update(f) && s.Error().empty());
    CHECK(f.camera.x == 2);
    CHECK(s.End(f));
}

static void luaValidation()
{
    ScriptingSystem s;
    ScriptingSystem::Frame f;
    for (const char* args : {"0/0, 1, 2", "1, 2, math.huge", "1, 2", "'1', 2, 3", "1e90, 2, 3"})
    {
        writeFile("invalid.lua", std::string("function Update() engine.setCamera(") + args + ") end");
        CHECK(s.Load("invalid.lua", f));
        CHECK(!s.Update(f));
        CHECK(f.camera == glm::vec3(0));
    }
    writeFile("stop.lua", "function Update() end function End() error('stop failed') end");
    CHECK(s.Load("stop.lua", f));
    CHECK(!s.End(f));
    CHECK(s.Error().find("stop failed") != std::string::npos);
    CHECK(s.End(f));
}
