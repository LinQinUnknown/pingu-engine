#include "World.h"

#include "LuaApi.h"

namespace
{
    // Example extension registered by the game, outside the script manager.
    int keyDown(lua_State* L)
    {
        const auto key = luaL_checkinteger(L, 1);
        if (key < GLFW_KEY_SPACE || key > GLFW_KEY_LAST)
            return luaL_error(L, "expected a GLFW key code");
        auto* window = glfwGetCurrentContext();
        lua_pushboolean(L, window && glfwGetKey(window, static_cast<int>(key)) == GLFW_PRESS);
        return 1;
    }
}

void World::CaptureFrame()
{
    frame.camera = camera.position;
    frame.delta = Engine::deltaTime;
    frame.elapsed = gameTime;
    frame.width = Engine::resX;
    frame.height = Engine::resY;
    auto capture = [](const auto& source, auto& target) {
        target.clear();
        target.reserve(source.size());
        for (const auto& item : source)
            target.push_back({item.position, item.rotation, item.scale, item.color, item.visible});
    };
    capture(meshObjects, frame.meshes);
    capture(modelObjects, frame.models);
    capture(modelLights, frame.lights);
}

void World::ApplyFrame()
{
    camera.position = frame.camera;
    auto apply = [](const auto& source, auto& target) {
        if (source.size() != target.size()) return;
        for (size_t i = 0; i < source.size(); ++i)
        {
            target[i].position = source[i].position;
            target[i].rotation = source[i].rotation;
            target[i].scale = source[i].scale;
            target[i].color = source[i].color;
            target[i].visible = source[i].visible;
        }
    };
    apply(frame.meshes, meshObjects);
    apply(frame.models, modelObjects);
    apply(frame.lights, modelLights);
}

void World::ScriptControl(ScriptingSystem::Command action)
{
    if (!scripts.Control(action, "src/scripts/scripts.txt", frame))
        std::cerr << scripts.Error() << '\n';
}

bool World::Init(GLFWwindow* window)
{
	gameTime = 0;
	frozen = false;
	// Set origin
	origin.position = glm::vec3(0.0f, 0.0f, 0.0f);
	origin.rotation = glm::vec3(0.0f, 0.0f, 0.0f);
	origin.scale = glm::vec3(1.0f, 1.0f, 1.0f);

	// Supports: texture_diffuse, texture_specular, texture_normal, texture_height
	std::vector<TextureStruct> defaultTexture
	{
		{ "texture_diffuse", "resources/textures/default.png" }
	};

	std::vector<TextureStruct> noiseTexture
	{
		{ "texture_diffuse", "resources/textures/noise.png" }
	};

	// Validate the scene before allocating GPU resources.
	if (!parser.Init("src/xml/scene.xml", static_cast<GLuint>(defaultTexture.size() + noiseTexture.size())))
		return false;

	// Create shaders
	if (!lightShader.Create("src/shaders/light.vert", "src/shaders/light.frag"))
		return false;
	if (!objectShader.Create("src/shaders/object.vert", "src/shaders/object.frag"))
	{
		lightShader.Delete();
		return false;
	}

	// Initialize camera
	camera.Init(Engine::resX, Engine::resY, glm::vec3(0.0f, 0.0f, 0.0f), 70.0f, 0.1f, 20.0f);

	// Initialize 1000 particles
	particleSystem.Init(1000);

	// Create meshes
	meshObjects.push_back(Mesh());
	meshObjects[0].CreateBuffers(Utils::cubeVertices, Utils::cubeIndices, defaultTexture,
		origin, glm::vec3(0.0f, 0.0f, -2.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(1.0f, 1.0f, 1.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	meshObjects.push_back(Mesh());
	meshObjects[1].CreateBuffers(Utils::pyramidVertices, Utils::pyramidIndices, noiseTexture,
		meshObjects[0], glm::vec3(2.0f, 0.0f, -2.0f), glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(1.0f, 1.0f, 1.0f), glm::vec3(0.0f, 1.0f, 1.0f));

	// Create mesh textures
	meshObjects[0].CreateTextures(objectShader.id, 0, GL_TEXTURE_2D, GL_LINEAR, GL_REPEAT);
	meshObjects[1].CreateTextures(objectShader.id, meshObjects[0].textures.size(), GL_TEXTURE_2D, GL_LINEAR, GL_REPEAT);

	// Create models
	parser.CreateModels(parser.scene, modelLights, modelObjects); // Initialize models from the XML
	if (modelLights.empty())
	{
		std::cerr << "ERROR: Scene requires at least one light." << std::endl;
		return false;
	}

	// Initialize GUI
	GuiDrawer::Init(window);

	// Scripts are optional. A broken script should not stop the renderer.
	scripts.Register("keyDown", keyDown);
	CaptureFrame();
	ScriptControl(ScriptingSystem::Command::Reload);
	ApplyFrame();

	return true;
}

void World::End()
{
	CaptureFrame();
	if (!scripts.End(frame))
		std::cerr << scripts.Error() << '\n';
	GuiDrawer::End();
	particleSystem.End();

	for (Mesh& meshObject : meshObjects)
	{
		meshObject.DeleteBuffers(); // Delete buffers
		meshObject.DeleteTextures(); // Delete textures
	}

	for (Model& modelLight : modelLights)
	{
		modelLight.DeleteBuffers(); // Delete buffers
		modelLight.DeleteTextures(); // Delete textures
	}
	for (Model& modelObject : modelObjects)
	{
		modelObject.DeleteBuffers(); // Delete buffers
		modelObject.DeleteTextures(); // Delete textures
	}

	// Delete shaders
	lightShader.Delete();
	objectShader.Delete();
}

void World::BeforeUpdate(GLFWwindow* window)
{
	glfwPollEvents(); // Take care of GLFW events
	GuiDrawer::ClearScene();

	// Treat camera inputs (WASD - move on X/Z axis, LEFT CTRL/SPACE - move on Y axis, SHIFT - speed modifier)
	ViewCamera().TreatInputs(window, Engine::deltaTime);
}

Camera& World::ViewCamera()
{
    if (GuiDrawer::PhotoMode() && !frozen)
    {
        photoCamera.Init(Engine::resX, Engine::resY, camera.position, camera.fovY,
                         camera.nearPlane, camera.farPlane);
        photoCamera.forward = camera.forward;
    }
    frozen = GuiDrawer::PhotoMode();
    return frozen ? photoCamera : camera;
}

void World::Simulate(GLFWwindow* window)
{
	if (frozen)
	{
		// Consume F5 transitions without queuing a reload for the first live frame.
		reloadHeld = glfwGetKey(window, GLFW_KEY_F5) == GLFW_PRESS;
		return;
	}
	gameTime += Engine::deltaTime;
	CaptureFrame();
	const bool reload = glfwGetKey(window, GLFW_KEY_F5) == GLFW_PRESS;
	if (reload && !reloadHeld) command = ScriptingSystem::Command::Reload;
	if (command != ScriptingSystem::Command::Idle) ScriptControl(command);
	command = ScriptingSystem::Command::Idle;
	reloadHeld = reload;
	if (!scripts.Update(frame))
		std::cerr << scripts.Error() << '\n';
	ApplyFrame();

	/* DEMO COLLISIONS:
	*  Code block to be removed from the framework after demo.
	*  Add WASD to control the cube and make it not clip through the pyramid
	*/
	if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
	{
		meshObjects[0].position += 5.0f * camera.forward * (float)Engine::deltaTime;
	}
	else if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
	{
		meshObjects[0].position += 5.0f * -camera.forward * (float)Engine::deltaTime;
	}
	if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)
	{
		meshObjects[0].position += 5.0f * -camera.right * (float)Engine::deltaTime;
	}
	else if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS)
	{
		meshObjects[0].position += 5.0f * camera.right * (float)Engine::deltaTime;
	}
	if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS)
	{
		meshObjects[0].position += 5.0f * -camera.up * (float)Engine::deltaTime;
	}
	else if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
	{
		meshObjects[0].position += 5.0f * camera.up * (float)Engine::deltaTime;
	}

	//if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS)
	//{
	//	ReloadModels(); // LAGGY AF
	//}

	// Scripts use the same emitter as the P shortcut.
	const int count = frame.emit + (glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS ? 5 : 0);
	frame.emit = 0;
	for (int i = 0; i < count; ++i)
		particleSystem.CreateParticle(GuiDrawer::particlePosition, GuiDrawer::particleColorBirth, GuiDrawer::particleColorDeath,
			GuiDrawer::particleSpeed, GuiDrawer::particleScaleBirth, GuiDrawer::particleScaleDeath, GuiDrawer::particleLifeTime);
	particleSystem.UpdateParticleData(Engine::deltaTime); // Update particle data

}

void World::Update(GLFWwindow* window)
{
	Simulate(window);
	auto& eye = frozen ? photoCamera : camera;
	eye.UpdateMatrices(view, projection);

	const Culler frustum(projection * view);

	// RENDER LIGHT SOURCES SECTION
	lightShader.Use(); // Use light source's shaders
	lightShader.InitMatrices(view, projection); // Send view and projection matrix to light source's shaders

	// Draw all lights of type MODEL from the XML
	for (Model& modelLight : modelLights)
	{
		if (modelLight.visible) modelLight.Draw(lightShader.id, &frustum);
	}

	// RENDER NORMAL OBJECTS SECTION
	objectShader.Use(); // Use object's shader
	// Send material data to object's shaders
	objectShader.InitMaterial(modelLights[0].position, modelLights[0].color, eye.position,
		frame.ambient, frame.diffuse, frame.specular, frame.shininess);
	objectShader.InitMatrices(view, projection); // Send view and projection matrix to object's shaders

	// Draw all objects of type MESH from the local buffers
	for (Mesh& meshObject : meshObjects)
	{
		const auto transform = Mesh::Transform(meshObject.position, meshObject.rotation, meshObject.scale);
		if (meshObject.visible && frustum.Visible(meshObject, transform))
			meshObject.Draw(objectShader.id, transform, meshObject.color);
	}

	// Draw all objects of type MODEL from the XML
	for (Model& modelObject : modelObjects)
	{
		if (modelObject.visible) modelObject.Draw(objectShader.id, &frustum);
	}

	// Draw all objects of type MESH from the local buffers created in the particle system
	particleSystem.DrawParticle(objectShader.id, origin);

	// Draw GUI
	command = GuiDrawer::Draw(&scripts);
}

void World::AfterUpdate(GLFWwindow* window)
{
	// Set resolution variables
	glfwGetFramebufferSize(window, &Engine::resX, &Engine::resY); // Get window sizes
	glViewport(0, 0, Engine::resX, Engine::resY); // Set viewport between bottom left and top right corner of the window
	if (Engine::resX > 0 && Engine::resY > 0)
		Engine::aspectRatio = static_cast<float>(Engine::resX) / Engine::resY;

	glfwSwapBuffers(window); // Swap front and back buffer
	glFlush(); // Empties buffers - improves performance
}

void World::ResolveCollisions()
{
    // The toolbar can toggle during rendering. Skip both transition edges.
    if (!frozen && !GuiDrawer::PhotoMode())
        CollisionManager::Uncollide(meshObjects, modelObjects);
}

void World::Run(GLFWwindow* window)
{
	Engine::previousTime = glfwGetTime();
	// Loop until window is closed
	while (!glfwWindowShouldClose(window))
	{
		Engine::SetTimeValues();
		BeforeUpdate(window);
		Update(window);
		AfterUpdate(window);

		ResolveCollisions();
		Engine::CheckErrorCodes(); // Check for GLAD error codes
	}
}

void World::ReloadModels()
{
	if (!parser.Init("src/xml/scene.xml", meshObjects[0].textures.size() + meshObjects[1].textures.size()))
		return;
	parser.CreateModels(parser.scene, modelLights, modelObjects); // Initialize models from the XML
}