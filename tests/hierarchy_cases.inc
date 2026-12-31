static void sceneEdits()
{
    writeFile("graph.xml", R"(<scene version="2">
      <gameObject id="rig"><transform><position x="3" y="2" z="1"/>
        <rotation x="25" y="30" z="10"/><scale x="-2" y="2" z="2"/></transform>
        <children><gameObject id="arm" name="Twin">
          <transform><position x="1" y="2" z="3"/><rotation x="35" y="0" z="20"/></transform>
          <components><script path="arm.lua"/></components>
          <children><gameObject id="lamp"><components><light/><script path="lamp.lua"/></components></gameObject></children>
        </gameObject></children>
      </gameObject>
      <gameObject id="next" name="Twin"><transform><rotation x="0" y="90" z="0"/></transform>
        <components><script path="other.lua"/></components></gameObject>
      <gameObject id="zero"><transform><scale x="0" y="1" z="1"/></transform></gameObject>
      <gameObject id="stretch"><transform><scale x="3" y="1" z="1"/></transform></gameObject>
    </scene>)");
    XmlParser graph;
    CHECK(graph.Init("graph.xml", 0));
    std::vector<Model> lights, objects;
    graph.CreateModels(lights, objects);
    ScriptingSystem scripts;
    ScriptingSystem::Frame frame;
    frame.groups.resize(graph.groups.size());
    frame.lights.resize(lights.size());
    writeFile("scripts.txt", "");
    writeFile("lamp.lua", "function Update() end function End() engine.setCamera(1,0,0) end");
    writeFile("arm.lua", "function Update() end function End() local x=engine.camera() engine.setCamera(x+2,0,0) end");
    writeFile("other.lua", R"(function Update()
        assert(self.id == 'next' and self.index == 3)
        assert(not engine.exists('group',2) and engine.exists('group',3))
        engine.set(self.kind,self.index,'visible',false)
    end)");
    CHECK(scripts.Reload("scripts.txt", frame, graph.attachments));
    std::string error;
    using Kind = SceneEdit::Kind;
    auto edit = [&](Kind kind, std::string id, std::string parent = "", bool visible = true) {
        return graph.Apply({kind, graph.generation, id, parent, visible}, lights, objects, scripts, frame, error);
    };
    auto same = [](glm::mat4 a, glm::mat4 b) {
        for (int i = 0; i < 4; ++i) CHECK(glm::length(a[i] - b[i]) < 1e-4f);
    };
    SceneEdit inspect{Kind::Inspect, graph.generation, "arm", {}};
    inspect.changes.name = "Renamed";
    auto original = graph.Find("arm")->local;
    auto pose = original;
    pose.position.x += 3;
    pose.rotation.z = 90;
    pose.scale = glm::vec3(-2, 1, 3);
    inspect.changes.transform = pose;
    auto apply = [&] { return graph.Apply(inspect, lights, objects, scripts, frame, error); };
    CHECK(apply());
    CHECK(graph.Find("arm")->name == "Renamed" && graph.Find("arm")->scripts.front() == "arm.lua");
    const auto expected = graph.Find("rig")->world * Mesh::Transform(pose.position, pose.rotation, pose.scale);
    same(expected, graph.Find("arm")->world);
    same(expected, graph.Find("lamp")->world);
    same(expected, lights.front().TransformMatrix());
    inspect.changes.name = "Rejected";
    inspect.changes.transform->scale.x = 0;
    CHECK(!apply() && !error.empty() && graph.Find("arm")->name == "Renamed");
    same(expected, graph.Find("arm")->world);
    inspect.changes.transform = original;
    inspect.changes.lightColor = glm::vec3(1);
    CHECK(!apply());
    inspect.changes.lightColor.reset();
    inspect.changes.name = "Twin";
    CHECK(apply());
    const auto arm = graph.Find("arm")->world;
    const auto lamp = graph.Find("lamp")->world;
    for (auto target : {"arm", "lamp", "zero", "stretch", "missing"})
    {
        CHECK(!edit(Kind::Move, "arm", target) && !error.empty());
        CHECK(graph.Find("arm")->parent == 0);
        same(arm, graph.Find("arm")->world);
    }
    CHECK(edit(Kind::Move, "arm", "next"));
    CHECK(graph.Find("rig")->children.empty() && graph.Find("next")->children.size() == 1);
    same(arm, graph.Find("arm")->world);
    same(lamp, graph.Find("lamp")->world);
    graph.groups[2].position.x += 5;
    graph.Sync(lights, objects);
    CHECK(std::abs(lights.front().position.x - lamp[3].x - 5) < 1e-4f);
    const auto moved = graph.Find("lamp")->world;
    CHECK(edit(Kind::Move, "arm"));
    CHECK(!graph.Find("arm")->parent && graph.nodes.back().id == "lamp");
    graph.groups[2].position.x += 2;
    graph.Sync(lights, objects);
    same(moved, graph.Find("lamp")->world);
    CHECK(edit(Kind::Visibility, "lamp", "", false));
    CHECK(edit(Kind::Visibility, "arm", "", false));
    CHECK(edit(Kind::Visibility, "arm"));
    CHECK(!graph.Find("lamp")->effectiveVisible);
    CHECK(edit(Kind::Delete, "arm"));
    CHECK(!graph.Find("lamp") && !graph.Find("arm") && !lights[0].alive);
    CHECK(!edit(Kind::Delete, "arm") && !edit(Kind::Delete, ""));
    CHECK(scripts.Count() == 1 && graph.attachments.size() == 1 && frame.camera.x == 3);
    CHECK(scripts.Update(frame) && !frame.groups[2].visible);
    CHECK(!scripts.Load("arm.lua", frame, "group", 2));
    writeFile("scripts.txt", "arm.lua group 2\n");
    CHECK(scripts.Reload("scripts.txt", frame, graph.attachments) && scripts.Update(frame));
    CHECK(scripts.Count() == 1);
    CHECK(scripts.End(frame));
    const auto previous = graph.generation;
    CHECK(graph.Init("graph.xml", 0));
    lights.clear();
    graph.CreateModels(lights, objects);
    CHECK(!graph.Apply({Kind::Delete, previous, "arm", {}}, lights, objects, scripts, frame, error));
    CHECK(graph.Find("arm") && lights[0].alive);
}

void RegressionAccess::hierarchyHud()
{
    GuiDrawer::Init();
    GuiDrawer::Draw();
    writeFile("tree.xml", R"(<scene version="2"><gameObject id="a" name="Same"><children>
        <gameObject id="b" name="Same"><components><light/></components></gameObject>
        </children></gameObject><gameObject id="c" name="Same"/></scene>)");
    XmlParser scene;
    CHECK(scene.Init("tree.xml", 0));
    HierarchyPanel panel(scene);
    float displayWidth = 800;
    auto frame = [&](float x, float y, bool down, const InputSnapshot& input = InputSnapshot{}) {
        auto& io = ImGui::GetIO();
        io.DisplaySize = {displayWidth,600};
        io.MousePos = {x,y};
        io.MouseDown[0] = down;
        io.DeltaTime = 1.f / 60;
        ImGui::NewFrame();
        GuiDrawer::BuildHud(nullptr, input, &panel);
        ImGui::Render();
    };
    auto click = [&](float x, float y) {
        frame(x,y,false);
        frame(x,y,true);
        frame(x,y,false);
    };
    frame(0,0,false);
    click(560,18);
    auto* window = ImGui::FindWindowByName("##Hierarchy");
    CHECK(window && window->Active && window->Pos.y > 38 && (window->Flags & ImGuiWindowFlags_NoMove));
    click(145,161);
    CHECK(panel.selection == "b");
    auto* inspector = ImGui::FindWindowByName("##Inspector");
    CHECK(inspector && inspector->Active && inspector->Pos.x + inspector->Size.x == 792);
    CHECK(inspector->Pos.x > window->Pos.x + window->Size.x && inspector->Pos.y == window->Pos.y);
    CHECK((inspector->Flags & ImGuiWindowFlags_NoMove) && (inspector->Flags & ImGuiWindowFlags_NoResize));
    click(472,120);
    CHECK(panel.pending && panel.pending->id == "b" && !panel.pending->visible);
    panel.pending.reset();
    click(498,92);
    ImGui::GetIO().AddInputCharactersUTF8("Light");
    frame(498,92,false);
    CHECK(panel.pending && panel.pending->changes.name && panel.pending->changes.name->find("Light") != std::string::npos);
    panel.pending.reset();
    click(442,300);
    displayWidth = 600;
    frame(0,0,false);
    CHECK(!inspector->Active && window->DC.ChildWindows.Size == 2);
    const auto* top = window->DC.ChildWindows[0];
    const auto* bottom = window->DC.ChildWindows[1];
    CHECK(bottom->Active && top->Pos.y + top->Size.y <= bottom->Pos.y);
    CHECK(bottom->Pos.y + bottom->Size.y <= window->Pos.y + window->Size.y);
    displayWidth = 800;
    frame(0,0,false);
    CHECK(inspector->Active && panel.selection == "b");
    click(75,134);
    CHECK(panel.pending && panel.pending->id == "a" && !panel.pending->visible);
    panel.pending.reset();
    click(48,134);
    CHECK(panel.collapsed.count("a"));
    click(560,18);
    CHECK(!window->Active);
    click(560,18);
    CHECK(panel.selection == "b" && panel.collapsed.count("a"));
    click(450,18);
    CHECK(GuiDrawer::PhotoMode() && !window->Active && !inspector->Active);
    InputSnapshot input;
    input.edges.push_back({"toggleHud",true});
    frame(0,0,false,input);
    CHECK(!window->Active);
    input.edges = {{"exitPhoto",true}};
    frame(0,0,false,input);
    CHECK(window->Active && inspector->Active && panel.selection == "b");
    click(48,134);
    frame(145,161,false);
    frame(145,161,true);
    frame(145,93,true);
    CHECK(panel.Dragging() && ImGui::GetIO().WantCaptureMouse);
    frame(145,93,false);
    CHECK(panel.pending && panel.pending->id == "b" && panel.pending->parent.empty());
    panel.pending.reset();
    frame(145,161,false);
    frame(145,161,true);
    CHECK(panel.pressed == "b");
    // Use the last row's actual position, accounting for ImGui frame padding.
    const auto* tree = window->DC.ChildWindows[0];
    const float siblingY = tree->DC.CursorPosPrevLine.y + 11;
    CHECK(siblingY > 161 && siblingY < tree->Pos.y + tree->Size.y);
    frame(145,siblingY,true);
    CHECK(panel.drag == "b");
    frame(145,siblingY,false);
    if (!panel.pending) throw std::runtime_error("Drop on sibling failed at " + std::to_string(siblingY) + " " + panel.error);
    CHECK(panel.pending && panel.pending->id == "b" && panel.pending->parent == "c");
    panel.pending.reset();
    frame(145,161,false);
    frame(145,161,true);
    frame(145,siblingY,true);
    const int escape = ImGui::GetKeyIndex(ImGuiKey_Escape);
    CHECK(escape >= 0);
    ImGui::GetIO().KeysDown[escape] = true;
    frame(145,siblingY,true);
    ImGui::GetIO().KeysDown[escape] = false;
    frame(145,siblingY,false);
    CHECK(!panel.pending && !panel.Dragging());
    panel.pending.reset();
    click(48,134);
    click(353,134);
    frame(0,0,false);
    auto* modal = ImGui::FindWindowByName("Delete branch?");
    CHECK(modal && modal->Active && panel.deleting == "a");
    click(modal->Pos.x+50, modal->Pos.y+modal->Size.y-24);
    CHECK(panel.deleting.empty() && !panel.pending);
    frame(0,0,false);
    click(353,134);
    frame(0,0,false);
    click(modal->Pos.x+185, modal->Pos.y+modal->Size.y-24);
    CHECK(panel.pending && panel.pending->kind == SceneEdit::Kind::Delete && panel.pending->id == "a");
    GuiDrawer::End();
}

static void hierarchyPixels()
{
    triangleFixture();
    writeFile("pixels.xml", R"(<scene version="2">
      <gameObject id="rig"><children>
        <gameObject id="marker"><components><light/><meshRenderer model="tiny.obj"/></components></gameObject>
      </children></gameObject>
      <gameObject id="other"><components><meshRenderer model="tiny.obj"/></components></gameObject>
    </scene>)");
    XmlParser scene;
    CHECK(scene.Init("pixels.xml", 0));
    std::vector<Model> lights, objects;
    scene.CreateModels(lights, objects);
    ScriptingSystem scripts;
    ScriptingSystem::Frame frame;
    std::string error;
    Shader shader;
    CHECK(shader.Create(asset("src/shaders/light.vert").c_str(), asset("src/shaders/light.frag").c_str()));
    shader.Use();
    shader.InitMatrices(glm::mat4(1), glm::mat4(1));
    glViewport(0,0,64,64);
    glClearColor(0,0,0,1);
    auto rendered = [&](Model& model) {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        model.Draw(shader.id);
        unsigned char pixel[4]{};
        glReadPixels(39,39,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
        return pixel[0] == 255;
    };
    CHECK(rendered(lights[0]));
    SceneEdit inspect{SceneEdit::Kind::Inspect, scene.generation, "marker", {}};
    auto apply = [&] { return scene.Apply(inspect, lights, objects, scripts, frame, error); };
    inspect.changes.lightColor = glm::vec3(0, 1, 0);
    CHECK(apply() && !rendered(lights[0]));
    inspect.changes = {};
    inspect.changes.tint = glm::vec3(1, 0, 0);
    CHECK(apply() && rendered(lights[0]) && lights[0].color == glm::vec3(0, 1, 0));
    inspect.changes = {};
    inspect.changes.followLight = true;
    CHECK(apply() && !rendered(lights[0]) && !scene.Find("marker")->renderer->tint);
    inspect.changes = {};
    inspect.changes.lightColor = glm::vec3(1);
    CHECK(apply() && rendered(lights[0]));
    inspect.id = "other";
    inspect.changes = {};
    inspect.changes.tint = glm::vec3(0);
    CHECK(apply() && !rendered(objects[0]));
    inspect.changes.tint = glm::vec3(1);
    CHECK(apply() && rendered(objects[0]));
    for (bool visible : {false,true})
    {
        CHECK(scene.Apply({SceneEdit::Kind::Visibility,scene.generation,"rig",{},visible},
                          lights,objects,scripts,frame,error));
        CHECK(lights[0].visible && rendered(lights[0]) == visible);
    }
    CHECK(scene.Apply({SceneEdit::Kind::Delete,scene.generation,"rig",{}}, lights,objects,scripts,frame,error));
    CHECK(!lights[0].alive && !rendered(lights[0]) && rendered(objects[0]));
    CHECK(scene.nodes.size() == 1 && scene.nodes[0].id == "other");
    objects[0].DeleteBuffers();
    shader.Delete();
}
