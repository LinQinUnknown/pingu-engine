#pragma once
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <stdio.h>

#include "imgui/imgui.h"
#include "imgui/imgui_impl_glfw.h"
#include "imgui/imgui_impl_opengl3.h"

class GuiDrawer
{
	public:
		static void Init(GLFWwindow* window);
		static void End();
		static void Draw();
		static void ClearScene();

		static ImVec4 particlePosition;
		static ImVec4 particleColorBirth, particleColorDeath;
		static ImVec4 particleSpeed;
		static float particleScaleBirth, particleScaleDeath;
		static float particleLifeTime;
	private:
		friend struct RegressionAccess;
		static void BuildHud();
		static void ParticlePanel();
};