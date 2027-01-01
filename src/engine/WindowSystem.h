#pragma once
#include "InputManager.h"

struct GLFWwindow;
struct GLFWmonitor;

// Single-window backend. Only the main thread touches this interface.
class WindowSystem
{
public:
    // Optional backend adapter. The engine retains every GLFW registration.
    struct UiCallbacks
    {
        void (*key)(GLFWwindow*, int, int, int, int) = nullptr;
        void (*button)(GLFWwindow*, int, int, int) = nullptr;
        void (*scroll)(GLFWwindow*, double, double) = nullptr;
        void (*character)(GLFWwindow*, unsigned int) = nullptr;
        void (*focus)(GLFWwindow*, int) = nullptr;
        void (*enter)(GLFWwindow*, int) = nullptr;
        void (*monitor)(GLFWmonitor*, int) = nullptr;
    };
    static void SetUiCallbacks(UiCallbacks callbacks);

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
    static void CancelClose();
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
