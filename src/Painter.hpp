#pragma once
// Shows the panel with the keys on the finished picture of the game, with its own Direct3D 9.

#include "Hint.hpp"

#include <windows.h>

#include <d3d9.h>

#include <mutex>

namespace camera {

class Painter {
public:
    Painter();
    Painter(const Painter&) = delete;
    Painter& operator=(const Painter&) = delete;

    /// Steps into the drawing, the first time. Only when there is something to show: while the game starts, other plugins do the same.
    void begin();

    /// What the next pictures show, from 0 (nothing of it) to 1. When nothing new comes for a moment, it goes away.
    void show(const Hint& hint, float solid);

    // Direct3D calls these.
    void onPresent(IDirect3DDevice9& device);
    void onReset();

private:
    void draw(IDirect3DDevice9& device, IDirect3DSurface9& picture, float height);
    bool prepare(IDirect3DDevice9& device, float scale);
    void forgetTexture();

    std::mutex m_mutex; ///< the picture may be shown by another thread than the one that works it out
    Hint m_hint;
    float m_solid = 0;
    DWORD m_time = 0; ///< when that was said

    IDirect3DDevice9* m_device = nullptr;
    IDirect3DTexture9* m_texture = nullptr;
    Hint m_drawn; ///< what the texture shows
    float m_scale = 0;
    int m_width = 0, m_height = 0;
    bool m_hooked = false, m_failed = false;
};

} // namespace camera
