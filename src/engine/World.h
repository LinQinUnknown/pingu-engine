#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <stb/stb_image.h>
#include <glm/glm.hpp>
#include <vector>
#include <iostream>

#include "Utils.h"
#include "GuiDrawer.h"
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
		bool Init(GLFWwindow* window);
		void End();
		void Run(GLFWwindow* window);

		std::vector<Model> modelLights, modelObjects;
	private:
		void BeforeUpdate(GLFWwindow* window);
		void Update(GLFWwindow* window);
		void Simulate(GLFWwindow* window);
		void ResolveCollisions();
		Camera& ViewCamera();
		void AfterUpdate(GLFWwindow* window);
		void ReloadModels();

		// INSTANCES
		ScriptingSystem scripts;
        bool reloadHeld = false;
        ScriptingSystem::Command command = ScriptingSystem::Command::Idle;
        void ScriptControl(ScriptingSystem::Command action);
		ScriptingSystem::Frame frame;
		void CaptureFrame();
		void ApplyFrame();
		XmlParser parser;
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