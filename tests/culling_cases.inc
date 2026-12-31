static void boundsPlanes()
{
    const Culler clip(glm::mat4(1));
    Mesh mesh{};
    RegressionAccess::bounds(mesh, glm::vec3(-0.5f), glm::vec3(0.5f));
    for (int axis = 0; axis < 3; ++axis)
        for (float sign : {-1.f, 1.f})
            for (float distance : {1.25f, 1.5f, 1.51f})
            {
                glm::vec3 pos(0);
                pos[axis] = sign * distance;
                CHECK(clip.Visible(mesh, glm::translate(glm::mat4(1), pos)) == (distance <= 1.5f));
            }

    // The center is outside but a rotated corner crosses the right plane.
    CHECK(clip.Visible(mesh, Mesh::Transform({1.65f,0,0}, {0,0,45}, {1,1,1})));
    CHECK(!clip.Visible(mesh, Mesh::Transform({1.8f,0,0}, {0,0,45}, {1,1,1})));
    RegressionAccess::bounds(mesh, {9,-1,0}, {11,1,0});
    CHECK(!clip.Visible(mesh, glm::mat4(1)));
    CHECK(clip.Visible(mesh, Mesh::Transform({0,20,0}, {0,0,90}, {-2,0.5f,1})));
    CHECK(clip.Visible(mesh, Mesh::Transform({0,0,0}, {0,0,0}, {0,1,1})));
}

static void boundsCamera()
{
    Camera c;
    c.Init(640, 640, {5,2,1}, 90, 1, 10);
    Mesh m{};
    RegressionAccess::bounds(m, glm::vec3(-0.5f), glm::vec3(0.5f));
    m.rotation = glm::vec3(0);
    m.scale = glm::vec3(1);
    m.position = c.position + glm::vec3(4,0,6);
    Engine::aspectRatio = 2;
    CHECK(!Culler::MeshInFrustum(c, m));
    c.forward = glm::vec3(1,0,0);
    CHECK(Culler::MeshInFrustum(c, m));
    Engine::aspectRatio = 1;
    CHECK(!Culler::MeshInFrustum(c, m));
    m.position = c.position + glm::vec3(0.75f,0,0);
    CHECK(Culler::MeshInFrustum(c, m));
    m.position = c.position + glm::vec3(11,0,0);
    CHECK(!Culler::MeshInFrustum(c, m));
}

static void culledDraw()
{
    // A visible triangle with an offscreen pivot, then an offscreen triangle.
    writeFile("offset.obj",
        "o first\nv 9 -1 0\nv 11 -1 0\nv 10 1 0\nf 1 2 3\n"
        "o second\nv 29 -1 0\nv 31 -1 0\nv 30 1 0\nf 4 5 6\n");
    Model parent{}, model{};
    parent.position = parent.rotation = glm::vec3(0);
    parent.scale = glm::vec3(1);
    model.Import(parent, "offset.obj", {-10,0,-4}, glm::vec3(0), glm::vec3(1), glm::vec3(1));
    CHECK(RegressionAccess::meshes(model).size() == 2);
    Engine::aspectRatio = 1;
    Camera camera;
    camera.Init(64, 64, glm::vec3(0), 90, 1, 10);
    glm::mat4 view, projection;
    camera.UpdateMatrices(view, projection);
    const Culler frustum(projection * view);
    Shader s;
    CHECK(s.Create(asset("src/shaders/light.vert").c_str(), asset("src/shaders/light.frag").c_str()));
    s.Use();
    s.InitMatrices(view, projection);
    glViewport(0, 0, 64, 64);
    glClearColor(0, 0, 0, 1);
    const GLint location = glGetUniformLocation(s.id, "model");
    CHECK(location >= 0);
    for (float x : {-10.f, 0.f, -30.f})
    {
        model.position.x = x;
        const bool visible = x != 0;
        CHECK(Culler::ModelInFrustum(camera, model) == visible);
        glClear(GL_COLOR_BUFFER_BIT);
        // An unchanged sentinel proves rejection before draw, not just GPU clipping.
        const glm::mat4 sentinel(0);
        glUniformMatrix4fv(location, 1, GL_FALSE, glm::value_ptr(sentinel));
        model.Draw(s.id, &frustum);
        glm::mat4 submitted;
        glGetUniformfv(s.id, location, glm::value_ptr(submitted));
        CHECK(submitted[3].w == (visible ? 1.f : 0.f));
        unsigned char pixel[4]{};
        glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        CHECK(pixel[0] == (visible ? 255 : 0));
    }
    model.DeleteBuffers();
    s.Delete();
}
