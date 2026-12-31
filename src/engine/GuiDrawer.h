#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "ScriptingSystem.h"
#include "InputManager.h"

#include "imgui/imgui.h"
#include "imgui/imgui_impl_glfw.h"
#include "imgui/imgui_impl_opengl3.h"

class HierarchyPanel;
class ProjectPanel;

class GuiDrawer
{
	public:
		static void Init();
		static void End();
		static ScriptingSystem::Command Draw(const ScriptingSystem* scripts = nullptr, const InputSnapshot& input = {}, HierarchyPanel* hierarchy = nullptr, ProjectPanel* project = nullptr);
		static void ClearScene();
		static bool PhotoMode();

		static ImVec4 particlePosition;
		static ImVec4 particleColorBirth, particleColorDeath;
		static ImVec4 particleSpeed;
		static float particleScaleBirth, particleScaleDeath;
		static float particleLifeTime;
	private:
		friend struct RegressionAccess;
        friend class World;
        static void BeginFrame();
        static void EndFrame();
        static void ShowHierarchy();
		static ScriptingSystem::Command BuildHud(const ScriptingSystem* scripts, const InputSnapshot& input, HierarchyPanel* hierarchy = nullptr, ProjectPanel* project = nullptr);
		static void ParticlePanel();
};