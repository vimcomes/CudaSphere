#pragma once

#include <SDL2/SDL.h>
#include <functional>
#include <string>
#include <unordered_map>

class InputManager {
public:
    using KeyCallback = std::function<void()>;
    using MouseMoveCallback = std::function<void(int dx, int dy)>;
    using ScrollCallback = std::function<void(float dy)>;
    using DropFileCallback = std::function<void(const std::string& path)>;
    using EventCallback = std::function<void(const SDL_Event&)>;

    void bindKey(SDL_Keycode key, KeyCallback cb);
    void bindMouseMove(MouseMoveCallback cb);
    void bindScroll(ScrollCallback cb);
    void bindDropFile(DropFileCallback cb);
    void bindEvent(EventCallback cb);

    void processEvents(bool& running);

    bool isKeyDown(SDL_Keycode key) const;
    bool isMouseDown(Uint8 button) const;
    int mouseX() const { return mouseX_; }
    int mouseY() const { return mouseY_; }
    int mouseDX() const { return mouseDX_; }
    int mouseDY() const { return mouseDY_; }

private:
    std::unordered_map<SDL_Keycode, KeyCallback> keyCallbacks_;
    MouseMoveCallback mouseMoveCb_;
    ScrollCallback scrollCb_;
    DropFileCallback dropFileCb_;
    EventCallback eventCb_;

    const Uint8* keyboardState_ = nullptr;
    Uint32 mouseState_ = 0;
    int mouseX_ = 0, mouseY_ = 0;
    int mouseDX_ = 0, mouseDY_ = 0;
};
