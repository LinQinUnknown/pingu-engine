#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "ScriptingSystem.h"

#include "imgui/imgui.h"
#include "imgui/imgui_impl_glfw.h"
#include "imgui/imgui_impl_opengl3.h"

class GuiDrawer
{
	public:
		static void Init(GLFWwindow* window);
		static void End();
		static ScriptingSystem::Command Draw(const ScriptingSystem* scripts = nullptr);
		static void ClearScene();
		static bool PhotoMode();

		static ImVec4 particlePosition;
		static ImVec4 particleColorBirth, particleColorDeath;
		static ImVec4 particleSpeed;
		static float particleScaleBirth, particleScaleDeath;
		static float particleLifeTime;
	private:
		friend struct RegressionAccess;
		static ScriptingSystem::Command BuildHud(const ScriptingSystem* scripts);
		static void ParticlePanel();
};