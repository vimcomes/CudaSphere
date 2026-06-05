#include "input_manager.hpp"

void InputManager::bindKey(SDL_Keycode key, KeyCallback cb) {
    keyCallbacks_[key] = std::move(cb);
}

void InputManager::bindMouseMove(MouseMoveCallback cb) {
    mouseMoveCb_ = std::move(cb);
}

void InputManager::bindScroll(ScrollCallback cb) {
    scrollCb_ = std::move(cb);
}

void InputManager::bindDropFile(DropFileCallback cb) {
    dropFileCb_ = std::move(cb);
}

void InputManager::bindEvent(EventCallback cb) {
    eventCb_ = std::move(cb);
}

void InputManager::processEvents(bool& running) {
    keyboardState_ = SDL_GetKeyboardState(nullptr);
    mouseState_ = SDL_GetMouseState(&mouseX_, &mouseY_);
    mouseDX_ = 0;
    mouseDY_ = 0;

    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (eventCb_)
            eventCb_(e);

        if (e.type == SDL_QUIT) {
            running = false;
        }

        if (e.type == SDL_KEYDOWN) {
            auto it = keyCallbacks_.find(e.key.keysym.sym);
            if (it != keyCallbacks_.end())
                it->second();
        }

        if (e.type == SDL_MOUSEMOTION) {
            mouseDX_ = e.motion.xrel;
            mouseDY_ = e.motion.yrel;
            if (mouseMoveCb_)
                mouseMoveCb_(e.motion.xrel, e.motion.yrel);
        }

        if (e.type == SDL_MOUSEWHEEL) {
            if (scrollCb_)
                scrollCb_(static_cast<float>(e.wheel.y));
        }

        if (e.type == SDL_DROPFILE) {
            if (dropFileCb_)
                dropFileCb_(e.drop.file);
            SDL_free(e.drop.file);
        }
    }
}

bool InputManager::isKeyDown(SDL_Keycode key) const {
    if (!keyboardState_) return false;
    return keyboardState_[SDL_GetScancodeFromKey(key)] != 0;
}

bool InputManager::isMouseDown(Uint8 button) const {
    return (mouseState_ & SDL_BUTTON(button)) != 0;
}
