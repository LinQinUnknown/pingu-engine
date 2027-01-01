#include "WindowSystem.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <iostream>

namespace
{
    GLFWwindow* handle = nullptr;
    InputManager input;
    WindowSystem::UiCallbacks ui;
    bool vsync = false, inPhoto = false;

    struct Placement { int x = 64, y = 64, width = 800, height = 600; };
    Placement windowed;

    void defaults()
    {
        input.Bind("look", InputManager::Mouse(GLFW_MOUSE_BUTTON_RIGHT));
        input.Bind("forward", GLFW_KEY_W);
        input.Bind("back", GLFW_KEY_S);
        input.Bind("left", GLFW_KEY_A);
        input.Bind("right", GLFW_KEY_D);
        input.Bind("rise", GLFW_KEY_E);
        input.Bind("descend", GLFW_KEY_Q);
        input.Bind("fast", GLFW_KEY_LEFT_SHIFT);
        input.Bind("cubeForward", GLFW_KEY_UP);
        input.Bind("cubeBack", GLFW_KEY_DOWN);
        input.Bind("cubeLeft", GLFW_KEY_LEFT);
        input.Bind("cubeRight", GLFW_KEY_RIGHT);
        input.Bind("cubeUp", GLFW_KEY_SPACE);
        input.Bind("cubeDown", GLFW_KEY_LEFT_CONTROL);
        input.Bind("emit", GLFW_KEY_P);
        input.Bind("reload", GLFW_KEY_F5);
        input.Bind("toggleHud", GLFW_KEY_F10);
        input.Bind("exitPhoto", GLFW_KEY_ESCAPE);
    }

    // Forward the original events to the UI even when it captures gameplay input.
    void listen()
    {
        glfwSetKeyCallback(handle, [](GLFWwindow* w, int key, int scan, int action, int mods) {
            if (key == GLFW_KEY_S && action == GLFW_PRESS && (mods & GLFW_MOD_CONTROL))
                input.SaveScene();
            else if ((key == GLFW_KEY_Z || key == GLFW_KEY_Y) &&
                     action == GLFW_PRESS && (mods & GLFW_MOD_CONTROL))
            {
                if (key == GLFW_KEY_Y || (mods & GLFW_MOD_SHIFT)) input.RedoScene();
                else input.UndoScene();
            }
            else if (key >= 0 && action != GLFW_REPEAT) input.Button(key, action == GLFW_PRESS);
            if (ui.key) ui.key(w, key, scan, action, mods);
        });
        glfwSetMouseButtonCallback(handle, [](GLFWwindow* w, int button, int action, int mods) {
            input.Button(InputManager::Mouse(button), action == GLFW_PRESS);
            if (ui.button) ui.button(w, button, action, mods);
        });
        glfwSetWindowFocusCallback(handle, [](GLFWwindow* w, int focused) {
            input.Focus(focused != 0);
            if (ui.focus) ui.focus(w, focused);
        });
        glfwSetCursorEnterCallback(handle, [](GLFWwindow* w, int entered) {
            input.ResetMotion();
            if (ui.enter) ui.enter(w, entered);
        });
        glfwSetCursorPosCallback(handle, [](GLFWwindow*, double x, double y) { input.Cursor(x, y); });
        glfwSetScrollCallback(handle, [](GLFWwindow* w, double x, double y) {
            input.Scroll(x, y);
            if (ui.scroll) ui.scroll(w, x, y);
        });
        glfwSetDropCallback(handle, [](GLFWwindow* window, int count, const char** paths) {
            double x, y;
            glfwGetCursorPos(window, &x, &y);
            input.Drop(x, y, count, paths);
        });
        glfwSetCharCallback(handle, [](GLFWwindow* w, unsigned int c) {
            input.Character(c);
            if (ui.character) ui.character(w, c);
        });
        glfwSetMonitorCallback([](GLFWmonitor* monitor, int event) {
            if (ui.monitor) ui.monitor(monitor, event);
        });
        glfwSetJoystickCallback([](int id, int event) { input.Connection(id, event == GLFW_CONNECTED); });
        glfwSetWindowSizeCallback(handle, [](GLFWwindow*, int, int) { input.ResetMotion(); });
    }
}

int WindowSystem::Init()
{
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    return 0;
}

GLFWwindow* WindowSystem::Open(int width, int height, bool fullscreen)
{
    if (handle) return nullptr;
    handle = glfwCreateWindow(width, height, "Pingu Engine",
                              fullscreen ? glfwGetPrimaryMonitor() : nullptr, nullptr);
    if (handle) glfwMakeContextCurrent(handle);
    if (!handle || !gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cerr << "Failed to create OpenGL window or load GLAD\n";
        End();
        return nullptr;
    }
    input = InputManager{};
    windowed = Placement{};
    inPhoto = vsync = false;
    defaults();
    listen();
    input.Focus(glfwGetWindowAttrib(handle, GLFW_FOCUSED) != 0);
    return handle;
}

void WindowSystem::SetUiCallbacks(UiCallbacks callbacks)
{
    ui = callbacks;
}

void WindowSystem::End()
{
    ui = {};
    if (handle) glfwDestroyWindow(handle);
    handle = nullptr;
    glfwTerminate();
}

GLFWwindow* WindowSystem::Native() { return handle; }
InputManager& WindowSystem::Input() { return input; }
bool WindowSystem::ShouldClose() { return glfwWindowShouldClose(handle) != 0; }
void WindowSystem::RequestClose() { glfwSetWindowShouldClose(handle, GLFW_TRUE); }
void WindowSystem::CancelClose() { glfwSetWindowShouldClose(handle, GLFW_FALSE); }
void WindowSystem::Present() { glfwSwapBuffers(handle); }
double WindowSystem::Time() { return glfwGetTime(); }
bool WindowSystem::Fullscreen() { return glfwGetWindowMonitor(handle) != nullptr; }
void WindowSystem::Vsync(bool enabled)
{
    vsync = enabled;
    glfwSwapInterval(enabled ? 1 : 0);
}

WindowSystem::Metrics WindowSystem::Size()
{
    Metrics m{};
    glfwGetWindowSize(handle, &m.width, &m.height);
    glfwGetFramebufferSize(handle, &m.pixelsX, &m.pixelsY);
    glfwGetWindowContentScale(handle, &m.scaleX, &m.scaleY);
    return m;
}

void WindowSystem::SetFullscreen(bool enabled)
{
    if (enabled == Fullscreen()) return;
    if (enabled)
    {
        auto* monitor = glfwGetPrimaryMonitor();
        const auto* mode = monitor ? glfwGetVideoMode(monitor) : nullptr;
        if (!mode) return;
        glfwGetWindowPos(handle, &windowed.x, &windowed.y);
        glfwGetWindowSize(handle, &windowed.width, &windowed.height);
        glfwSetWindowMonitor(handle, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
    }
    else
        glfwSetWindowMonitor(handle, nullptr, windowed.x, windowed.y,
                             windowed.width, windowed.height, GLFW_DONT_CARE);
    input.ResetMotion();
    Vsync(vsync);
}

void WindowSystem::LockCursor(bool enabled)
{
    const int mode = enabled ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL;
    if (glfwGetInputMode(handle, GLFW_CURSOR) == mode) return;
    glfwSetInputMode(handle, GLFW_CURSOR, mode);
    input.ResetMotion();
}

InputSnapshot WindowSystem::Poll(bool captureKeys, bool captureMouse, bool photo)
{
    if (inPhoto != photo)
    {
        input.ResetContext();
        inPhoto = photo;
    }
    // A drag that began in the world stays with the camera until release.
    const bool locked = glfwGetInputMode(handle, GLFW_CURSOR) == GLFW_CURSOR_DISABLED;
    input.Capture(captureKeys && !photo, captureMouse && !locked);
    glfwPollEvents();
    auto result = input.Consume();
    const auto size = Size();
    const bool look = result.Down("look") && size.width > 0 && size.height > 0;
    if (look != locked || result.Pressed("look")) result.dx = result.dy = 0;
    LockCursor(look);
    return result;
}
