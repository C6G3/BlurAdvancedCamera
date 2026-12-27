#pragma once
// Shows on the finished picture of the game, with its own Direct3D 9, what the plugin has to say: the panel with the keys, the mark of the
// player's car on the map of the race's display, and the names of other players who walk.

#include "Hint.hpp"

#include <windows.h>

#include <d3d9.h>

#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace camera {

class Painter {
public:
    Painter();
    Painter(const Painter&) = delete;
    Painter& operator=(const Painter&) = delete;

    /// Steps into the drawing, the first time. Only when there is something to show: while the game starts, other plugins do the same.
    void begin();

    /// The panel in the next pictures, from 0 (nothing of it) to 1. When nothing new comes for a moment, it goes away.
    void show(const Hint& hint, float solid);

    /// The mark in this picture: from its middle, where 1 is the right and the upper edge.
    void showMark(float x, float y, float solid);

    /// The names in this picture. Each stands on its place, which is counted as that of the mark.
    struct Name {
        std::string text; ///< UTF-8
        float x = 0, y = 0;
        float size = 1;
        float solid = 1;
    };
    void showNames(std::vector<Name> names);

    // Direct3D calls these.
    void onPresent(IDirect3DDevice9& device);
    void onReset();

private:
    /// Something that is drawn once, and then only laid over the picture.
    class Sprite {
    public:
        /// Makes a texture of it, unless there is one. False: Direct3D has no room for it.
        bool prepare(IDirect3DDevice9& device, const std::function<Drawing()>& draw);
        /// Its upper left corner, in pixels from that of the picture, and how many times as large as it was drawn.
        void lay(IDirect3DDevice9& device, float left, float top, float solid, float size = 1) const;
        float width() const { return m_width; }
        float height() const { return m_height; }
        void forget();

    private:
        IDirect3DTexture9* m_texture = nullptr;
        float m_width = 0, m_height = 0;
    };

    void forgetAll();
    bool prepare(IDirect3DDevice9& device, bool hasPanel, bool hasMark, bool hasNames);
    void draw(IDirect3DDevice9& device, IDirect3DSurface9& picture, float width, float height, bool hasPanel, bool hasMark, bool hasNames) const;

    std::mutex m_mutex; ///< the picture may be shown by another thread than the one that works it out
    Hint m_hint;
    float m_solid = 0;
    DWORD m_time = 0; ///< when that was said
    struct {
        float x = 0, y = 0, solid = 0;
        int age = 0; ///< pictures since it was said
    } m_mark;
    std::vector<Name> m_names;
    int m_namesAge = 0;

    IDirect3DDevice9* m_device = nullptr;
    float m_scale = 0;
    Sprite m_panel, m_tile;
    std::map<std::string, Sprite> m_written; ///< the names
    Hint m_drawn; ///< what the panel shows
    bool m_hooked = false, m_failed = false;
};

} // namespace camera
