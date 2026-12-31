// The lua case runs from the packaged executable directory.
static void script()
{
    XmlParser packaged;
    CHECK(packaged.Init("src/xml/scene.xml", 0));
    CHECK(packaged.nodes.size() == 4 && packaged.nodes.back().id == "scimitar");
    ScriptingSystem scripts;
    ScriptingSystem::Frame f;
    CHECK(scripts.Reload("src/scripts/scripts.txt", f));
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

static void luaGameplay()
{
    ScriptingSystem s;
    ScriptingSystem::Frame f;
    f.meshes.resize(2);
    f.models.resize(1);
    f.lights.resize(1);
    auto jump = +[](lua_State* L) {
        ScriptingSystem::Context(L).models.at(0).position.y += 3;
        return 0;
    };
    CHECK(s.Register("jump", jump));
    CHECK(!s.Register("jump", jump) && !s.Register("get", jump));
    writeFile("game.lua", R"(
        function Update(dt)
            assert(engine.count("mesh") == 2)
            engine.jump()
            local x,y,z = engine.get("model",1,"position")
            assert(y == 3)
            engine.set("mesh",2,"rotation",0,90,0)
            engine.set("mesh",1,"visible",false)
            engine.set("model",1,"scale",2,3,4)
            engine.set("light",1,"color",1,0.5,0)
            engine.material("ambient",0.5,0.25,1)
            engine.material("shininess",64)
            assert(engine.material("shininess") == 64)
            engine.emit(8)
        end
    )");
    CHECK(s.Load("game.lua", f));
    CHECK(!s.Register("late", jump));
    CHECK(s.Update(f));
    CHECK(f.models.front().position.y == 3 && f.models.front().scale == glm::vec3(2,3,4));
    CHECK(!f.meshes[0].visible && f.meshes[1].rotation.y == 90);
    CHECK(f.lights[0].color == glm::vec3(1,0.5f,0));
    CHECK(f.ambient == glm::vec3(0.5f,0.25f,1) && f.shininess == 64 && f.emit == 8);
    CHECK(s.End(f));
    for (const char* bad : {"engine.get('light',0,'color')", "engine.get('model',2,'position')",
                            "engine.emit(1001)", "engine.set('mesh',1,'visible',1)",
                            "engine.material('shininess',0)", "engine.get('mesh',1,'bad')"})
    {
        writeFile("rollback.lua", std::string("function Update() engine.set('light',1,'color',0,0,0) ") + bad + " end");
        CHECK(s.Load("rollback.lua", f));
        CHECK(!s.Update(f));
        CHECK(f.lights[0].color == glm::vec3(1,0.5f,0));
    }
}

static void luaReload()
{
    ScriptingSystem s;
    ScriptingSystem::Frame f;
    f.meshes.resize(2);
    f.delta = 0.5;
    writeFile("spin.lua", Utils::GetFileContents(asset("src/scripts/spin.lua").c_str()));
    writeFile("scripts.txt", "spin.lua mesh 1\nspin.lua mesh 2 # separate instance\n");
    CHECK(s.Reload("scripts.txt", f));
    CHECK(s.Update(f));
    CHECK(f.meshes[0].rotation.y == 30 && f.meshes[1].rotation.y == 30);
    writeFile("spin.lua", R"(
        local n = 0
        function Init() engine.setCamera(3, 0, 0) end
        function Update(dt)
            n = n + 1
            engine.set(self.kind, self.index, "position", n, 0, 0)
        end
    )");
    writeFile("broken.lua", "function Update(");
    for (const char* entry : {"broken.lua", "spin.lua mesh 3", "spin.lua mesh 1", "spin.lua mesh"})
    {
        writeFile("scripts.txt", std::string("spin.lua mesh 1\n") + entry);
        CHECK(!s.Reload("scripts.txt", f));
        CHECK(s.Error().find("scripts.txt:2") != std::string::npos);
        CHECK(f.camera.x == 0);
    }
    CHECK(s.Update(f));
    CHECK(f.meshes[0].rotation.y == 60 && f.meshes[1].rotation.y == 60);
    writeFile("scripts.txt", "spin.lua mesh 1\nspin.lua mesh 2");
    CHECK(s.Reload("scripts.txt", f));
    CHECK(f.camera.x == 3);
    CHECK(s.Update(f));
    CHECK(f.meshes[0].position.x == 1 && f.meshes[1].position.x == 1);
    writeFile("scripts.txt", "# disable all\n");
    CHECK(s.Reload("scripts.txt", f));
    CHECK(s.Update(f) && f.meshes[0].position.x == 1);
}
