static void frustumPlanes()
{
    Engine::aspectRatio = 2;
    Camera c;
    c.Init(800, 400, glm::vec3(3, 2, 1), 90, 1, 10);
    Mesh mesh{};
    Model model{};
    mesh.scale = model.scale = glm::vec3(0.25f, 1, 0.5f);
    auto visible = [&](glm::vec3 offset, bool expected) {
        mesh.position = model.position = c.position + offset;
        CHECK(Culler::MeshInFrustum(c, mesh) == expected);
        CHECK(Culler::ModelInFrustum(c, model) == expected);
    };
    for (float sign : {-1.f, 1.f})
    {
        visible({sign * 8.5f, 0, -4}, true);
        visible({sign * 9.5f, 0, -4}, false);
        visible({0, sign * 4.5f, -4}, true);
        visible({0, sign * 5.f, -4}, false);
    }
    visible({0, 0, -0.5f}, true);
    visible({0, 0, -0.25f}, false);
    visible({0, 0, -10.5f}, true);
    visible({0, 0, -10.75f}, false);
}

static void cameraTurn()
{
    Camera c;
    c.Init(640, 640, glm::vec3(-3, 1, 2), 90, 1, 10);
    c.forward = glm::vec3(1, 0, 0);
    Mesh m{};
    m.scale = glm::vec3(1);
    m.position = c.position + glm::vec3(4, 0, 6);
    glm::mat4 view, projection;
    Engine::aspectRatio = 1;
    c.UpdateMatrices(view, projection);
    CHECK(!Culler::MeshInFrustum(c, m));
    Engine::aspectRatio = 2;
    c.UpdateMatrices(view, projection);
    CHECK(Culler::MeshInFrustum(c, m));
    const auto clip = projection * view * glm::vec4(m.position, 1);
    CHECK(std::abs(clip.x / clip.w - 0.75f) < 1e-5f);
    for (float depth : {1.f, 10.f})
    {
        const auto p = projection * view * glm::vec4(c.position + depth * c.forward, 1);
        CHECK(std::abs(p.z / p.w - (depth == 1 ? -1.f : 1.f)) < 1e-5f);
    }
}

static void unequalRadii()
{
    std::vector<Mesh> meshes(1);
    std::vector<Model> models(1);
    meshes[0].scale = glm::vec3(1, 4, 1);
    models[0].scale = glm::vec3(1, 1, 2);
    models[0].position = glm::vec3(8, 3, 1);
    meshes[0].position = glm::vec3(7, 3, 1);
    for (int i = 0; i < 3; ++i)
    {
        CollisionManager::Uncollide(meshes, models);
        CHECK(meshes[0].position == glm::vec3(5, 3, 1));
        CHECK(models[0].position == glm::vec3(8, 3, 1));
    }
}

static void particleMotion()
{
    ParticleSystem p;
    p.Init(2);
    p.CreateParticle(ImVec4(1,2,3,0), ImVec4(), ImVec4(), ImVec4(2,-3,4,0), 2, 1, 2);
    const auto start = RegressionAccess::pool(p).back();
    CHECK(start.active && start.position == glm::vec3(1,2,3));
    CHECK(glm::length(start.speed - glm::vec3(2,-3,4)) <= 0.87f);
    p.UpdateParticleData(0);
    CHECK(RegressionAccess::pool(p).back().position == start.position);
    p.UpdateParticleData(0.25);
    p.UpdateParticleData(0.5);
    const auto& current = RegressionAccess::pool(p).back();
    CHECK(glm::length(current.position - start.position - start.speed * 0.75f) < 1e-5f);
    CHECK(current.lifeRemaining == 1.25f);
    p.UpdateParticleData(3);
    CHECK(!current.active);
    const auto stopped = current.position;
    p.UpdateParticleData(1);
    CHECK(current.position == stopped);
    p.Init(1);
    emit(p, 9, -1);
    CHECK(!RegressionAccess::pool(p).front().active);
    emit(p, 7, 1);
    CHECK(RegressionAccess::pool(p).front().position.x == 7);
    p.End();
}

static void luaRecovery()
{
    writeFile("bad.lua", "function broken(");
    writeFile("valid.lua", "counter = 0\nfunction tick() counter = counter + 1 return counter end");
    std::ostringstream result;
    auto* saved = std::cout.rdbuf(result.rdbuf());
    try {
        ScriptingSystem::CallFunctionByName("bad.lua", "broken");
        ScriptingSystem::CallFunctionByName("valid.lua", "missing");
        ScriptingSystem::CallFunctionByName("valid.lua", "tick");
        ScriptingSystem::CallFunctionByName("valid.lua", "tick");
    } catch (...) {
        std::cout.rdbuf(saved);
        throw;
    }
    std::cout.rdbuf(saved);
    const auto output = result.str();
    CHECK(output.size() >= 4 && output.substr(output.size() - 4) == "1\n1\n");
}

static void contextRestart()
{
    CHECK(glfwGetCurrentContext() == window);
    CHECK(glGetError() == GL_NO_ERROR);
    Engine::End(window);
    window = nullptr;
    CHECK(Engine::Init() == 0);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    window = Engine::CreateWindow(96, 64, false);
    CHECK(window && glfwGetCurrentContext() == window);
    CHECK(Engine::resX == 96 && Engine::resY == 64 && Engine::aspectRatio == 1.5f);
    Shader s;
    objectShader(s);
    s.Delete();
    gui();
}

static void idleInput()
{
    Camera c;
    c.Init(64, 64, glm::vec3(3, 2, 1), 60, 0.1f, 20);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);
    c.TreatInputs(window, 0.5);
    CHECK(glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_NORMAL);
    CHECK(c.position == glm::vec3(3, 2, 1));
    CHECK(c.forward == glm::vec3(0, 0, -1));
    CHECK(c.right == glm::vec3(1, 0, 0));
}

static void frameClock()
{
    Engine::previousTime = 0;
    for (double t : {1.0, 2.5, 6.0})
    {
        const double previous = Engine::previousTime;
        glfwSetTime(t);
        Engine::SetTimeValues();
        CHECK(Engine::elapsedTime >= t && Engine::elapsedTime <= glfwGetTime());
        CHECK(Engine::previousTime == Engine::elapsedTime);
        CHECK(Engine::deltaTime == Engine::elapsedTime - previous);
    }
}

static void importRecovery()
{
    Model parent{}, m{};
    parent.position = parent.rotation = glm::vec3(0);
    parent.scale = glm::vec3(1);
    auto read = [&](const char* path) {
        m.Import(parent, path, glm::vec3(0), glm::vec3(0), glm::vec3(1), glm::vec3(1));
    };
    writeFile("empty.obj", "");
    read("missing.obj");
    CHECK(RegressionAccess::meshes(m).empty());
    read("empty.obj");
    CHECK(RegressionAccess::meshes(m).empty());
    writeFile("quad.obj", "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf 1 2 3 4\n");
    read("quad.obj");
    const auto& parts = RegressionAccess::meshes(m);
    CHECK(parts.size() == 1 && parts.front().indices.size() == 6);
    for (auto i : parts.front().indices) CHECK(i < parts.front().vertices.size());
    m.DeleteBuffers();
}

static void textureRows()
{
    // Four bytes per row also work with the default GL pack/unpack alignment.
    writeFile("gray.pgm", "P5\n4 2\n255\nabcdefgh");
    GLuint id;
    glGenTextures(1, &id);
    Texture t;
    t.Create("gray.pgm", 0, GL_TEXTURE1);
    t.Bind(GL_TEXTURE_2D, id);
    CHECK(t.GenerateMipmap(GL_NEAREST, GL_CLAMP_TO_BORDER) == -1);
    CHECK(t.GenerateMipmap(GL_NEAREST, GL_CLAMP_TO_EDGE) == 0);
    GLint value;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &value);
    CHECK(value == GL_TEXTURE1);
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, &value);
    CHECK(value == GL_CLAMP_TO_EDGE);
    unsigned char pixels[8]{};
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RED, GL_UNSIGNED_BYTE, pixels);
    CHECK(std::string(reinterpret_cast<char*>(pixels), 8) == "efghabcd");
    t.Unbind();
    t.Delete(id);
}

static void lightPixels()
{
    Shader s;
    CHECK(s.Create(asset("src/shaders/light.vert").c_str(), asset("src/shaders/light.frag").c_str()));
    s.Use();
    s.InitMatrices(glm::mat4(1), glm::mat4(1));
    Mesh parent{}, m{};
    parent.position = parent.rotation = glm::vec3(0);
    parent.scale = glm::vec3(1);
    m.CreateBuffers(Utils::quadVertices, Utils::quadIndices, parent, glm::vec3(0),
                    glm::vec3(0), glm::vec3(1), glm::vec3(1, 0.5f, 0.25f));
    glViewport(0, 0, 32, 32);
    glDisable(GL_DITHER);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    m.Draw(s.id);
    unsigned char pixel[4]{};
    glReadPixels(16, 16, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    CHECK(pixel[0] == 255 && std::abs(pixel[1] - 128) <= 1 && std::abs(pixel[2] - 64) <= 1);
    m.position.x = 3;
    glClear(GL_COLOR_BUFFER_BIT);
    m.Draw(s.id);
    glReadPixels(16, 16, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    CHECK(!pixel[0] && !pixel[1] && !pixel[2]);
    m.DeleteBuffers();
    s.Delete();
}

static void particleInterpolation()
{
    Shader s;
    objectShader(s);
    s.Use();
    s.InitMatrices(glm::mat4(1), glm::mat4(1));
    Mesh parent{};
    parent.position = parent.rotation = glm::vec3(0);
    parent.scale = glm::vec3(1);
    ParticleSystem p;
    p.Init(1);
    p.CreateParticle(ImVec4(), ImVec4(1,0,0,1), ImVec4(0,0,1,0), ImVec4(), 2, 0, 4);
    const float initial = RegressionAccess::pool(p).front().scaleBirth;
    const auto color = glGetUniformLocation(s.id, "objColor");
    const auto matrix = glGetUniformLocation(s.id, "model");
    CHECK(color >= 0 && matrix >= 0);
    for (float life : {0.75f, 0.5f, 0.25f})
    {
        p.UpdateParticleData(1);
        p.DrawParticle(s.id, parent);
        glm::vec3 rgb;
        glm::mat4 transform;
        glGetUniformfv(s.id, color, glm::value_ptr(rgb));
        glGetUniformfv(s.id, matrix, glm::value_ptr(transform));
        CHECK(glm::length(rgb - glm::vec3(life, 0, 1 - life)) < 1e-5f);
        CHECK(std::abs(glm::length(glm::vec3(transform[0])) - initial * life) < 1e-5f);
    }
    p.End();
    s.Delete();
}
