void RegressionAccess::undoScene()
{
    World w;
    w.project.files = ProjectFiles(fs::absolute("level-test/Assets"));
    auto& store = w.project.scene;
    auto& graph = w.parser;
    CHECK(store.Open(graph, w.project.files, 0));
    CHECK(graph.CreateModels(w.modelLights, w.modelObjects));
    using Kind = SceneEdit::Kind;
    const auto gen = graph.generation;
    SceneEdit drag{Kind::Inspect, gen, "lit", {}};
    auto pose = graph.Find("lit")->local;
    for (int i = 1; i <= 5; ++i)
    {
        pose.position.x = float(i);
        drag.changes.transform = pose;
        CHECK(w.Edit(drag, 123));
    }
    CHECK(store.Dirty() && w.Undo() && !store.Dirty() && !w.Undo());
    CHECK(graph.Find("lit")->local.position.x == 1.2345678f);
    CHECK(w.Redo() && store.Dirty() && !w.Redo());
    CHECK(graph.Find("lit")->local.position.x == 5 && w.modelLights.front().position.x == 5);
    CHECK(w.Undo() && !store.Dirty());
    CHECK(w.Edit({Kind::Move, gen, "lit", "rig"}));
    CHECK(!w.Redo());
    CHECK(w.Edit({Kind::Delete, gen, "rig", {}}));
    CHECK(!graph.Find("lit") && !w.modelLights.front().alive);
    CHECK(w.Undo() && graph.Find("lit") && w.modelLights.front().alive && store.Dirty());
    CHECK(w.Undo() && !store.Dirty() && graph.attachments.size() == 1);
    CHECK(w.Redo() && graph.Find("lit")->parent == 0);
    CHECK(w.Redo() && !graph.Find("lit") && !w.modelLights.front().alive);
    CHECK(w.Undo() && w.Undo() && !store.Dirty());
    CHECK(w.Edit({Kind::Visibility, gen, "other", {}, true}));
    store.requested = true;
    CHECK(store.Update(graph) && !store.Dirty());
    CHECK(w.Undo() && store.Dirty());
    CHECK(w.Redo() && !store.Dirty());
    CHECK(w.Undo() && store.Dirty());
    CHECK(w.Edit({Kind::Visibility, gen, "other", {}, true}) && !store.Dirty());
}

static void sceneStore()
{
    fs::remove_all("level-test");
    fs::create_directories("src/xml");
    const std::string demo = R"(<scene version="2">
        <gameObject id="rig"><children>
          <gameObject id="lit"><components><light/><script path="spin.lua"/></components></gameObject>
        </children></gameObject>
        <gameObject id="remove"/>
        <gameObject id="other"/>
    </scene>)";
    writeFile("src/xml/scene.xml", demo);
    ProjectFiles files(fs::absolute("level-test/Assets"));
    SceneStore store;
    XmlParser graph;
    CHECK(store.Open(graph, files, 0));
    CHECK(!fs::exists(store.Path()));
    std::vector<Model> lights, objects;
    CHECK(graph.CreateModels(lights, objects));
    ScriptingSystem scripts;
    ScriptingSystem::Frame frame;
    std::string error;
    using Kind = SceneEdit::Kind;
    auto edit = [&](SceneEdit action) {
        CHECK(graph.Apply(action, lights, objects, scripts, frame, error));
        store.Changed(graph);
    };
    edit({Kind::Delete, graph.generation, "remove", {}});
    edit({Kind::Move, graph.generation, "lit", "other"});
    edit({Kind::Visibility, graph.generation, "other", {}, false});
    lights[0].position.y = 42; // gameplay motion, not part of the editor change
    graph.Sync(lights, objects);
    SceneEdit action{Kind::Inspect, graph.generation, "lit", {}};
    action.changes.name = "Lamp & <shade>";
    auto pose = graph.Find("lit")->local;
    pose.position.x = 1.2345678f;
    pose.rotation = {10, 40, -60};
    pose.scale = {-2, .5f, 4};
    action.changes.transform = pose;
    action.changes.lightColor = glm::vec3(.2f,.4f,.8f);
    edit(action);
    lights[0].rotation = glm::vec3(90);
    lights[0].color = glm::vec3(0);
    graph.Sync(lights,objects);
    CHECK(!store.Update(graph));
    CHECK(store.Dirty() && !fs::exists(store.Path()));
    store.requested = true;
    CHECK(store.Update(graph));
    CHECK(!store.Dirty() && store.error.empty() && fs::is_regular_file(store.Path()));
    CHECK(Utils::GetFileContents("src/xml/scene.xml") == demo);

    XmlParser restored;
    SceneStore reopened;
    CHECK(reopened.Open(restored, files, 0));
    CHECK(restored.nodes.size() == 3 && !restored.Find("remove"));
    const auto* lamp = restored.Find("lit");
    CHECK(lamp && lamp->parent == 1 && restored.nodes[1].id == "other");
    CHECK(lamp->visible && !lamp->effectiveVisible && lamp->name == "Lamp & <shade>");
    CHECK(lamp->local.position == glm::vec3(pose.position.x, 0, 0));
    CHECK(lamp->local.rotation == pose.rotation && lamp->local.scale == pose.scale);
    CHECK(lamp->light->color == *action.changes.lightColor);
    CHECK(restored.attachments.size() == 1 && restored.attachments[0].id == "lit");
    CHECK(reopened.Save(restored));

    RegressionAccess::undoScene();

    // Reject concurrent changes, including malformed input, without overwriting it.
    const std::string broken = "<broken>";
    writeFile("level-test/Scenes/scene.xml", broken);
    restored.nodes.front().name = "Edited";
    reopened.Changed(restored);
    CHECK(!reopened.Save(restored) && reopened.Dirty() && !reopened.error.empty());
    CHECK(reopened.Open(restored, files, 0) && !reopened.error.empty());
    CHECK(!reopened.Save(restored));
    CHECK(Utils::GetFileContents("level-test/Scenes/scene.xml") == broken);
}
