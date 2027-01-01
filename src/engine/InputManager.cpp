#include "InputManager.h"

bool InputSnapshot::Pressed(const std::string& action) const
{
    for (const auto& edge : edges)
        if (edge.down && edge.action == action) return true;
    return false;
}

bool InputSnapshot::Released(const std::string& action) const
{
    for (const auto& edge : edges)
        if (!edge.down && edge.action == action) return true;
    return false;
}

void InputManager::Refresh(const std::string& action)
{
    bool down = false;
    for (int code : bindings.at(action))
        if (pending.keys.count(code)) { down = true; break; }
    if (pending.Down(action) == down) return;
    if (down) pending.held.insert(action);
    else pending.held.erase(action);
    pending.edges.push_back({action, down});
}

void InputManager::Bind(const std::string& action, int code)
{
    bindings[action].insert(code);
    Refresh(action);
}

void InputManager::Unbind(const std::string& action)
{
    if (pending.held.erase(action)) pending.edges.push_back({action, false});
    bindings.erase(action);
}

void InputManager::Button(int code, bool down)
{
    if (down && (!pending.focused || (code < 0 ? captureMouse : captureKeys))) return;
    const bool changed = down ? pending.keys.insert(code).second : pending.keys.erase(code) != 0;
    if (!changed) return;
    for (const auto& entry : bindings)
        if (entry.second.count(code)) Refresh(entry.first);
}

void InputManager::ResetMotion()
{
    positioned = false;
    pending.dx = pending.dy = 0;
}

void InputManager::ResetContext()
{
    const bool focused = pending.focused;
    pending = InputSnapshot{};
    pending.focused = focused;
    ResetMotion();
}

void InputManager::Focus(bool focused)
{
    pending.focused = focused;
    if (!focused)
    {
        const auto held = pending.held;
        ResetContext();
        for (const auto& name : held) pending.edges.push_back({name, false});
    }
    ResetMotion();
}

void InputManager::Capture(bool keyboard, bool mouse)
{
    if (captureKeys == keyboard && captureMouse == mouse) return;
    captureKeys = keyboard;
    captureMouse = mouse;
    const auto keys = pending.keys;
    for (int code : keys)
        if (code < 0 ? mouse : keyboard) Button(code, false);
    if (keyboard) pending.text.clear();
    if (mouse) pending.scrollX = pending.scrollY = 0;
    ResetMotion();
}

void InputManager::Cursor(double x, double y)
{
    if (positioned && pending.focused && !captureMouse)
    {
        pending.dx += x - pending.x;
        pending.dy += y - pending.y;
    }
    pending.x = x;
    pending.y = y;
    positioned = true;
}

void InputManager::Scroll(double x, double y)
{
    if (!pending.focused || captureMouse) return;
    pending.scrollX += x;
    pending.scrollY += y;
}

void InputManager::Drop(double x, double y, int count, const char** paths)
{
    if (count > 0) pending.drops.push_back({x, y, {paths, paths + count}});
}

void InputManager::Character(char32_t c)
{
    if (pending.focused && !captureKeys) pending.text += c;
}

void InputManager::Connection(int device, bool connected)
{
    pending.connections.push_back({device, connected});
}

InputSnapshot InputManager::Consume()
{
    InputSnapshot result = pending;
    pending.saveScene = pending.undoScene = pending.redoScene = false;
    pending.edges.clear();
    pending.connections.clear();
    pending.drops.clear();
    pending.text.clear();
    pending.dx = pending.dy = pending.scrollX = pending.scrollY = 0;
    return result;
}
