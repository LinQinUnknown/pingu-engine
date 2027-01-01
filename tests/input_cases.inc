static void inputEdges()
{
    InputManager in;
    in.Bind("jump", 'A');
    in.Bind("jump", 'B');
    in.Button('A', true);
    in.Button('A', true); // Repeat
    in.Button('B', true);
    in.Button('A', false);
    const auto first = in.Consume();
    CHECK(first.Down("jump") && first.Pressed("jump") && !first.Released("jump"));
    CHECK(first.edges.size() == 1);
    const auto held = in.Consume();
    CHECK(held.edges.empty() && held.Down("jump"));
    in.Button('B', false);
    in.Button('A', true);
    in.Button('A', false);
    const auto tap = in.Consume();
    CHECK(tap.edges.size() == 3 && !tap.edges[0].down && tap.edges[1].down && !tap.edges[2].down);
    CHECK(tap.Pressed("jump") && tap.Released("jump") && !tap.Down("jump"));
    CHECK(first.Down("jump") && in.Consume().edges.empty());
    in.Unbind("jump");
    in.Button('A', true);
    CHECK(!in.Consume().Down("jump"));
}

static void inputRouting()
{
    InputManager in;
    in.Bind("look", InputManager::Mouse(1));
    in.Bind("move", 'W');
    in.Capture(true, true);
    in.Button('W', true);
    in.Button(InputManager::Mouse(1), true);
    in.Scroll(1, 2);
    in.Character(U'a');
    auto blocked = in.Consume();
    CHECK(blocked.keys.empty() && blocked.text.empty() && blocked.scrollY == 0);
    in.Capture(false, false);
    in.Button('W', true);
    in.Button(InputManager::Mouse(1), true);
    CHECK(in.Consume().Down("look"));
    in.Focus(false);
    const auto lost = in.Consume();
    CHECK(!lost.focused && lost.keys.empty() && lost.Released("look") && lost.Released("move"));
    in.Focus(true);
    in.Cursor(100, 200);
    in.Cursor(102, 197);
    in.Scroll(1, 1);
    in.Scroll(0, 2);
    in.Connection(2, true);
    in.Character(U'a');
    const auto motion = in.Consume();
    CHECK(motion.dx == 2 && motion.dy == -3 && motion.scrollY == 3);
    CHECK(motion.connections.size() == 1 && motion.text == U"a");
    in.ResetMotion();
    in.Cursor(900, 600);
    const auto next = in.Consume();
    CHECK(next.x == 900 && next.dx == 0 && next.scrollY == 0 && next.text.empty());
    in.Button('W', true);
    in.ResetContext();
    CHECK(!in.Consume().Down("move"));
}

static void inputReplay()
{
    auto replay = [](int rate) {
        Camera c;
        c.Init(800, 600, glm::vec3(0), 70, 0.1f, 20);
        InputManager in;
        in.Bind("look", InputManager::Mouse(1));
        in.Bind("forward", 'W');
        in.Button(InputManager::Mouse(1), true);
        in.Cursor(0, 0);
        for (int i = 1; i <= rate; ++i)
        {
            in.Cursor(i * 480.0 / rate, i * 120.0 / rate);
            c.TreatInputs(in.Consume(), 1.0 / rate);
        }
        in.Button('W', true);
        for (int i = 0; i < rate; ++i) c.TreatInputs(in.Consume(), 1.0 / rate);
        CHECK(std::abs(glm::length(c.position) - 2.5f) < 0.001f);
        CHECK(c.forward.x > 0.6f && c.forward.y < -0.1f);
        return c.position;
    };
    CHECK(glm::length(replay(30) - replay(120)) < 0.001f);
}

static void inputCallbacks()
{
    auto& in = WindowSystem::Input();
    in.Focus(true); // Hidden CI windows have no OS keyboard focus.
    const auto drop = glfwSetDropCallback(window, nullptr);
    CHECK(drop);
    glfwSetDropCallback(window, drop);
    const char* files[] = {"first.png", "next.obj"};
    drop(window, 2, files);
    auto dropped = in.Consume();
    CHECK(dropped.drops.size() == 1 && dropped.drops.front().paths.size() == 2);
    CHECK(dropped.drops.front().paths.back() == "next.obj" && in.Consume().drops.empty());
    const auto key = glfwSetKeyCallback(window, nullptr);
    CHECK(key);
    glfwSetKeyCallback(window, key);
    const auto scroll = glfwSetScrollCallback(window, nullptr);
    const auto character = glfwSetCharCallback(window, nullptr);
    CHECK(scroll && character);
    glfwSetScrollCallback(window, scroll);
    glfwSetCharCallback(window, character);

    GuiDrawer::Init();
    CHECK(glfwSetKeyCallback(window, key) == key);
    key(window, GLFW_KEY_S, 0, GLFW_PRESS, GLFW_MOD_CONTROL);
    const auto save = in.Consume();
    CHECK(save.saveScene && !save.Down("back") && !in.Consume().saveScene);
    key(window, GLFW_KEY_S, 0, GLFW_RELEASE, 0);
    key(window, GLFW_KEY_Z, 0, GLFW_PRESS, GLFW_MOD_CONTROL);
    CHECK(in.Consume().undoScene && !in.Consume().undoScene);
    key(window, GLFW_KEY_Z, 0, GLFW_RELEASE, 0);
    for (int code : {GLFW_KEY_Y, GLFW_KEY_Z})
    {
        key(window, code, 0, GLFW_PRESS, GLFW_MOD_CONTROL | (code == GLFW_KEY_Z ? GLFW_MOD_SHIFT : 0));
        const auto redo = in.Consume();
        CHECK(redo.redoScene && !redo.undoScene && !in.Consume().redoScene);
        key(window, code, 0, GLFW_RELEASE, 0);
    }
    CHECK(glfwSetScrollCallback(window, scroll) == scroll);
    CHECK(glfwSetCharCallback(window, character) == character);
    auto& io = ImGui::GetIO();
    scroll(window, 1, 2);
    character(window, 'a');
    const auto shared = in.Consume();
    CHECK(shared.scrollX == 1 && shared.scrollY == 2 && shared.text == U"a");
    CHECK(io.MouseWheelH == 1 && io.MouseWheel == 2);
    CHECK(io.InputQueueCharacters.Size == 1 && io.InputQueueCharacters[0] == 'a');

    in.Capture(true, true);
    scroll(window, 0, 3);
    character(window, 'b');
    const auto captured = in.Consume();
    CHECK(captured.scrollY == 0 && captured.text.empty());
    CHECK(io.MouseWheel == 5 && io.InputQueueCharacters.Size == 2);
    in.Capture(false, false);
    key(window, GLFW_KEY_F5, 0, GLFW_PRESS, 0);
    key(window, GLFW_KEY_F5, 0, GLFW_REPEAT, 0);
    CHECK(ImGui::GetIO().KeysDown[GLFW_KEY_F5]);
    key(window, GLFW_KEY_F5, 0, GLFW_RELEASE, 0);
    auto tap = in.Consume();
    CHECK(tap.Pressed("reload") && tap.Released("reload") && tap.edges.size() == 2);
    CHECK(!in.Consume().Pressed("reload") && !ImGui::GetIO().KeysDown[GLFW_KEY_F5]);
    WindowSystem::Poll(false, false, true);
    key(window, GLFW_KEY_F5, 0, GLFW_PRESS, 0);
    const auto resumed = WindowSystem::Poll(false, false, false);
    CHECK(!resumed.Down("reload") && !resumed.Pressed("reload"));
    key(window, GLFW_KEY_F5, 0, GLFW_RELEASE, 0);
    const auto size = WindowSystem::Size();
    CHECK(size.width > 0 && size.pixelsX > 0 && size.scaleX > 0);
    glfwSetWindowSize(window, 126, 84);
    WindowSystem::Poll(false, false, false);
    Engine::RefreshViewport();
    const auto resized = WindowSystem::Size();
    CHECK(resized.width == 126 && resized.height == 84);
    CHECK(Engine::resX == resized.pixelsX && Engine::resY == resized.pixelsY);
    CHECK(std::abs(Engine::aspectRatio - float(resized.pixelsX) / resized.pixelsY) < 1e-5f);
    WindowSystem::LockCursor(true);
    CHECK(glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_DISABLED);
    WindowSystem::LockCursor(false);
    CHECK(glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_NORMAL);
    WindowSystem::RequestClose();
    CHECK(WindowSystem::ShouldClose());
    GuiDrawer::End();
    CHECK(glfwSetScrollCallback(window, scroll) == scroll);
    in.Focus(true);
    scroll(window, 0, 4);
    CHECK(in.Consume().scrollY == 4);
    GuiDrawer::Init();
    character(window, 'c');
    CHECK(ImGui::GetIO().InputQueueCharacters.Size == 1);
    CHECK(in.Consume().text == U"c");
    GuiDrawer::End();
}
