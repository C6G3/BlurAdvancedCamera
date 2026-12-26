#include "Painter.hpp"

#include "Hook.hpp"
#include "Log.hpp"
#include "game/Addresses.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <utility>

namespace camera {
namespace {

// Where the panel is on a screen with 1080 lines: under the boxes with the position, and as far from the edge.
constexpr float kLeft = 145, kTop = 392;
constexpr DWORD kPatience = 250; ///< milliseconds without news: then nothing of it is true any more

Painter* g_painter = nullptr;

HRESULT(WINAPI* g_present)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*) = nullptr;
HRESULT(WINAPI* g_presentChain)(IDirect3DSwapChain9*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD) = nullptr;
HRESULT(WINAPI* g_reset)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*) = nullptr;

/// Holds a COM object and gives it back at the end.
template <class T>
class Com {
public:
    Com() = default;
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
    ~Com()
    {
        if (m_object != nullptr)
            m_object->Release();
    }
    T* get() const { return m_object; }
    T* operator->() const { return m_object; }
    T** put() { return &m_object; }

private:
    T* m_object = nullptr;
};

/// The device the game draws with, null until it has one.
IDirect3DDevice9* gameDevice()
{
    const char* display = *reinterpret_cast<const char* const*>(blur::address::kDisplay);
    return display != nullptr ? *reinterpret_cast<IDirect3DDevice9* const*>(display + blur::address::kDeviceInDisplay) : nullptr;
}

/// The place of a function in the table every COM object starts with.
std::uintptr_t virtualFunction(void* object, int index) { return reinterpret_cast<std::uintptr_t>((*static_cast<void***>(object))[index]); }

/// While a picture is being shown. Of the two functions for that one may call the other, and only the first one draws.
struct Showing {
    static inline std::atomic<bool> s_isGoing = false;
    const bool isFirst = !s_isGoing.exchange(true);
    ~Showing()
    {
        if (isFirst)
            s_isGoing = false;
    }
};

HRESULT WINAPI onPresent(IDirect3DDevice9* device, const RECT* source, const RECT* target, HWND window, const RGNDATA* dirty)
{
    const Showing showing;
    if (showing.isFirst)
        g_painter->onPresent(*device);
    return g_present(device, source, target, window, dirty);
}

HRESULT WINAPI onPresentChain(IDirect3DSwapChain9* chain, const RECT* source, const RECT* target, HWND window, const RGNDATA* dirty, DWORD flags)
{
    const Showing showing;
    Com<IDirect3DDevice9> device;
    if (showing.isFirst && SUCCEEDED(chain->GetDevice(device.put())))
        g_painter->onPresent(*device.get());
    return g_presentChain(chain, source, target, window, dirty, flags);
}

HRESULT WINAPI onReset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* parameters)
{
    g_painter->onReset();
    return g_reset(device, parameters);
}

} // namespace

Painter::Painter() { g_painter = this; }

void Painter::begin()
{
    if (m_hooked)
        return;
    IDirect3DDevice9* const device = gameDevice();
    if (device == nullptr)
        return;
    m_hooked = true;
    bool drawing = hook(virtualFunction(device, 17), &camera::onPresent, g_present) && hook(virtualFunction(device, 16), &camera::onReset, g_reset);
    Com<IDirect3DSwapChain9> chain;
    if (SUCCEEDED(device->GetSwapChain(0, chain.put())))
        drawing = hook(virtualFunction(chain.get(), 3), &onPresentChain, g_presentChain) && drawing;
    if (!drawing)
        warning("The plugin can't draw on the game's picture, so it can't show the keys of the free camera there.");
}

void Painter::show(const Hint& hint, float solid)
{
    const std::lock_guard lock(m_mutex);
    if (solid > 0)
        m_hint = hint;
    m_solid = solid;
    m_time = GetTickCount();
}

void Painter::onReset()
{
    const std::lock_guard lock(m_mutex);
    forgetTexture();
}

void Painter::forgetTexture()
{
    if (IDirect3DTexture9* const texture = std::exchange(m_texture, nullptr))
        texture->Release();
}

void Painter::onPresent(IDirect3DDevice9& device)
{
    const std::lock_guard lock(m_mutex);
    if (m_failed || m_solid <= 0 || GetTickCount() - m_time > kPatience || device.TestCooperativeLevel() != D3D_OK)
        return;
    if (&device != m_device) { // the game made itself a new one
        forgetTexture();
        m_device = &device;
    }
    Com<IDirect3DSurface9> picture;
    D3DSURFACE_DESC size{};
    if (FAILED(device.GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, picture.put())) || FAILED(picture->GetDesc(&size)))
        return;
    const auto height = static_cast<float>(size.Height);
    if (!prepare(device, height / 1080))
        return;

    // Whatever the game was drawing on last: afterwards everything is as it was.
    Com<IDirect3DStateBlock9> state;
    Com<IDirect3DSurface9> oldTarget, oldDepth;
    if (FAILED(device.CreateStateBlock(D3DSBT_ALL, state.put())))
        return;
    device.GetRenderTarget(0, oldTarget.put());
    device.GetDepthStencilSurface(oldDepth.put());
    draw(device, *picture.get(), height);
    device.SetRenderTarget(0, oldTarget.get());
    device.SetDepthStencilSurface(oldDepth.get());
    state->Apply();
}

/// The panel as a texture, drawn anew when something else stands on it.
bool Painter::prepare(IDirect3DDevice9& device, float scale)
{
    if (m_texture != nullptr && m_drawn == m_hint && m_scale == scale)
        return true;
    forgetTexture();
    const Drawing drawing = camera::draw(m_hint, scale);
    const auto width = static_cast<UINT>(drawing.width), height = static_cast<UINT>(drawing.height);
    const bool made = SUCCEEDED(device.CreateTexture(width, height, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &m_texture, nullptr))
                   || SUCCEEDED(device.CreateTexture(width, height, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &m_texture, nullptr));
    D3DLOCKED_RECT target{};
    if (!made || FAILED(m_texture->LockRect(0, &target, nullptr, 0))) {
        m_failed = true;
        warning("Direct3D has no room for the panel with the keys of the free camera ({} x {}).", width, height);
        return false;
    }
    for (UINT row = 0; row < height; ++row)
        std::memcpy(static_cast<char*>(target.pBits) + row * target.Pitch, drawing.pixels.data() + row * width, width * sizeof(std::uint32_t));
    m_texture->UnlockRect(0);
    m_drawn = m_hint;
    m_scale = scale;
    m_width = drawing.width;
    m_height = drawing.height;
    return true;
}

void Painter::draw(IDirect3DDevice9& device, IDirect3DSurface9& picture, float height)
{
    device.SetRenderTarget(0, &picture);
    device.SetDepthStencilSurface(nullptr);
    const bool ownScene = SUCCEEDED(device.BeginScene());

    D3DSURFACE_DESC size{};
    picture.GetDesc(&size);
    const D3DVIEWPORT9 whole{0, 0, size.Width, size.Height, 0, 1};
    device.SetViewport(&whole);
    device.SetVertexShader(nullptr);
    device.SetPixelShader(nullptr);
    device.SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
    constexpr std::pair<D3DRENDERSTATETYPE, DWORD> kStates[] = {
        {D3DRS_ZENABLE, FALSE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE},
        {D3DRS_SCISSORTESTENABLE, FALSE}, {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_LIGHTING, FALSE},
        {D3DRS_FOGENABLE, FALSE}, {D3DRS_SRGBWRITEENABLE, FALSE}, {D3DRS_COLORWRITEENABLE, 0x7}, {D3DRS_CLIPPING, TRUE},
        {D3DRS_CLIPPLANEENABLE, 0}, {D3DRS_ALPHABLENDENABLE, TRUE}, {D3DRS_SEPARATEALPHABLENDENABLE, FALSE}, {D3DRS_BLENDOP, D3DBLENDOP_ADD},
        {D3DRS_SRCBLEND, D3DBLEND_ONE}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA}};
    for (const auto& [name, value] : kStates)
        device.SetRenderState(name, value);
    constexpr std::pair<D3DTEXTURESTAGESTATETYPE, DWORD> kStage[] = {
        {D3DTSS_COLOROP, D3DTOP_MODULATE}, {D3DTSS_COLORARG1, D3DTA_TEXTURE}, {D3DTSS_COLORARG2, D3DTA_DIFFUSE},
        {D3DTSS_ALPHAOP, D3DTOP_MODULATE}, {D3DTSS_ALPHAARG1, D3DTA_TEXTURE}, {D3DTSS_ALPHAARG2, D3DTA_DIFFUSE},
        {D3DTSS_TEXCOORDINDEX, 0}, {D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE}, {D3DTSS_RESULTARG, D3DTA_CURRENT}};
    for (const auto& [name, value] : kStage)
        device.SetTextureStageState(0, name, value);
    device.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    device.SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    constexpr std::pair<D3DSAMPLERSTATETYPE, DWORD> kSampler[] = {
        {D3DSAMP_MINFILTER, D3DTEXF_POINT}, {D3DSAMP_MAGFILTER, D3DTEXF_POINT}, {D3DSAMP_MIPFILTER, D3DTEXF_NONE},
        {D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP}, {D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP}, {D3DSAMP_SRGBTEXTURE, FALSE}};
    for (const auto& [name, value] : kSampler)
        device.SetSamplerState(0, name, value);

    struct Corner {
        float x, y, z, w;
        D3DCOLOR colour;
        float u, v;
    };
    const auto solid = static_cast<DWORD>(std::lround(std::clamp(m_solid, 0.0f, 1.0f) * 255));
    const D3DCOLOR colour = D3DCOLOR_ARGB(solid, solid, solid, solid);
    const float unit = height / 1080;
    const float left = std::round(kLeft * unit) - 0.5f, top = std::round(kTop * unit) - 0.5f; // a pixel's middle is at a whole number here
    const float right = left + static_cast<float>(m_width), bottom = top + static_cast<float>(m_height);
    const Corner fan[] = {{left, top, 0, 1, colour, 0, 0}, {right, top, 0, 1, colour, 1, 0}, {right, bottom, 0, 1, colour, 1, 1}, {left, bottom, 0, 1, colour, 0, 1}};
    device.SetTexture(0, m_texture);
    device.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, fan, sizeof(Corner));
    if (ownScene)
        device.EndScene();
}

} // namespace camera
