#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <stb/stb_image.h>
#include <glm/glm.hpp>
#include <vector>
#include <deque>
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
        struct HistoryEntry
        {
            std::string id;
            size_t generation = 0;
            unsigned widget = 0;
            size_t removed = 0;
            bool placed = false, deleted = false, restartScripts = false;
            std::vector<GameObject> before;
            std::vector<ScriptingSystem::Attachment> attachments;
        };
        using History = std::deque<HistoryEntry>;
        History history, future;
        void ClearHistory(History& entries);
        bool Transfer(History& from, History& to);
        void Record(HistoryEntry entry);
        void Release(const HistoryEntry& entry);
        bool Edit(const SceneEdit& edit, unsigned widget = 0);
        bool Undo() { return Transfer(history, future); }
        bool Redo() { return Transfer(future, history); }
        bool GuardClose();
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