#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

// Value snapshot. No platform handles or references into the producer.
struct InputSnapshot
{
    struct Edge { std::string action; bool down; };
    struct Connection { int device; bool connected; };
    std::set<int> keys;
    std::set<std::string> held;
    std::vector<Edge> edges;
    std::vector<Connection> connections;
    struct Drop { double x, y; std::vector<std::string> paths; };
    std::vector<Drop> drops;
    std::u32string text;
    double x = 0, y = 0, dx = 0, dy = 0, scrollX = 0, scrollY = 0;
    bool focused = true, saveScene = false, undoScene = false, redoScene = false;

    bool Down(const std::string& action) const { return held.count(action) != 0; }
    bool Pressed(const std::string& action) const;
    bool Released(const std::string& action) const;
    int Axis(const std::string& negative, const std::string& positive) const
    {
        return int(Down(positive)) - int(Down(negative));
    }
};

class InputManager
{
public:
    // Nonnegative physical IDs preserve the old keyDown API. Buttons use negative IDs.
    static int Mouse(int button) { return -1 - button; }
    void Bind(const std::string& action, int code);
    void Unbind(const std::string& action);
    void RedoScene() { if (pending.focused) pending.redoScene = true; }
    void UndoScene() { if (pending.focused) pending.undoScene = true; }
    void SaveScene() { if (pending.focused) pending.saveScene = true; }
    void Button(int code, bool down);
    void Focus(bool focused);
    void Capture(bool keyboard, bool mouse);
    void Cursor(double x, double y);
    void ResetMotion();
    void Scroll(double x, double y);
    void Drop(double x, double y, int count, const char** paths);
    void Character(char32_t c);
    void Connection(int device, bool connected);
    void ResetContext();
    InputSnapshot Consume();

private:
    void Refresh(const std::string& action);
    std::map<std::string, std::set<int>> bindings;
    InputSnapshot pending;
    bool captureKeys = false, captureMouse = false, positioned = false;
};
