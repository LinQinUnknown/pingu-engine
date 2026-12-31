#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <stb/stb_image.h>
#include <glm/glm.hpp>
#include <vector>
#include <iostream>

#include "Utils.h"
#include "GuiDrawer.h"
#include "HierarchyPanel.h"
#include "ProjectPanel.h"
#include "Placement.h"
#include "XMLParser.h"
#include "Camera.h"
#include "Shader.h"
#include "Mesh.h"
#include "Culler.h"
#include "CollisionManager.h"
#include "ParticleSystem.h"
#include "ScriptingSystem.h"

class World
{
	friend struct RegressionAccess;
	public:
		bool Init(const ProjectFiles::Path& assets = ProjectFiles::DefaultRoot());
		void End();
		void Run();

		std::vector<Model> modelLights, modelObjects;
	private:
		void BeforeUpdate();
		void Update();
		void Simulate();
		void ResolveCollisions();
		Camera& ViewCamera();
		void AfterUpdate();

		// INSTANCES
		ScriptingSystem scripts;
        std::shared_ptr<const InputSnapshot> input = std::make_shared<InputSnapshot>();
        ScriptingSystem::Command command = ScriptingSystem::Command::Idle;
        void ScriptControl(ScriptingSystem::Command action);
		ScriptingSystem::Frame frame;
		void CaptureFrame();
		void ApplyFrame();
		XmlParser parser;
        HierarchyPanel hierarchy{parser};
        ProjectPanel project;
        Placement placement;
        void UpdatePlacement();
		ParticleSystem particleSystem;
		Shader objectShader, lightShader;
		Camera camera, photoCamera;
		bool frozen = false;
		double gameTime = 0;
		std::vector<Mesh> meshLights, meshObjects;
		Mesh origin;

		// UNIFORMS
		glm::mat4 view, projection;
};