#pragma once
#include "InputManager.h"

struct GLFWwindow;

// Single-window backend. Only the main thread touches this interface.
class WindowSystem
{
public:
    struct Metrics
    {
        int width, height, pixelsX, pixelsY;
        float scaleX, scaleY;
    };
    static int Init();
    static GLFWwindow* Open(int width, int height, bool fullscreen);
    static GLFWwindow* Native();
    static void End();
    static bool ShouldClose();
    static void RequestClose();
    static void Present();
    static double Time();
    static Metrics Size();
    static bool Fullscreen();
    static void SetFullscreen(bool enabled);
    static void Vsync(bool enabled);
    static void LockCursor(bool enabled);
    static InputManager& Input();
    static InputSnapshot Poll(bool captureKeys, bool captureMouse, bool photo);
};
