#include "Engine.h"
#include "WindowSystem.h"

GLint Engine::resX, Engine::resY;
float Engine::aspectRatio = 1;

double Engine::previousTime = 0.0;
double Engine::elapsedTime = 0.0;
double Engine::deltaTime = 0.0;

int Engine::Init() { return WindowSystem::Init(); }
void Engine::End(GLFWwindow*) { WindowSystem::End(); }

GLFWwindow* Engine::CreateWindow(int width, int height, bool fullscreen)
{
    auto* window = WindowSystem::Open(width, height, fullscreen);
    if (window) RefreshViewport();
    return window;
}

void Engine::RefreshViewport()
{
    const auto size = WindowSystem::Size();
    resX = size.pixelsX;
    resY = size.pixelsY;
    if (resX > 0 && resY > 0)
    {
        aspectRatio = static_cast<float>(resX) / resY;
        glViewport(0, 0, resX, resY);
    }
}

void Engine::SetTimeValues()
{
	elapsedTime = WindowSystem::Time();
	deltaTime = elapsedTime - previousTime;
	previousTime = elapsedTime;
}

void Engine::EnableVsync(bool isEnabled)
{
	WindowSystem::Vsync(isEnabled);
}

void Engine::CheckErrorCodes()
{
	GLenum errCode;

	if ((errCode = glGetError()) != GL_NO_ERROR)
	{
		std::cout << errCode << std::endl;
	}
}