#include "Letters.hpp"

#include <algorithm>
#include <cmath>

namespace camera {
namespace {

constexpr int kFine = 4; ///< Windows draws them so many times as large; the average of all these pixels gives soft and even edges

std::wstring wide(const std::string& text)
{
    std::wstring result(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), static_cast<int>(result.size()));
    return result;
}

} // namespace

Letters::Letters(const std::string& utf8, const wchar_t* face, int weight, float height)
{
    const std::wstring text = wide(utf8);
    const HDC dc = CreateCompatibleDC(nullptr);
    const HFONT font = CreateFontW(-static_cast<int>(std::lround(height * kFine)), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                   OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
    const HGDIOBJ oldFont = SelectObject(dc, font);
    SIZE size{};
    const int count = static_cast<int>(text.size());
    GetTextExtentPoint32W(dc, text.data(), count, &size);
    m_width = std::clamp<int>(size.cx / kFine + 2, 1, 2000);
    m_height = std::clamp<int>(size.cy / kFine + 1, 1, 400);

    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), m_width * kFine, -m_height * kFine, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    void* bits = nullptr;
    const HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    m_cover.resize(static_cast<std::size_t>(m_width) * m_height);
    if (bitmap != nullptr) {
        const HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
        SetTextColor(dc, RGB(255, 255, 255));
        SetBkMode(dc, TRANSPARENT);
        TextOutW(dc, kFine / 2, 0, text.data(), count);
        GdiFlush();
        const auto* pixels = static_cast<const std::uint32_t*>(bits);
        for (int y = 0; y < m_height * kFine; ++y)
            for (int x = 0; x < m_width * kFine; ++x)
                m_cover[y / kFine * m_width + x / kFine] += static_cast<float>(pixels[y * m_width * kFine + x] >> 8 & 255) / (255.0f * kFine * kFine);
        SelectObject(dc, oldBitmap);
        DeleteObject(bitmap);
    }
    SelectObject(dc, oldFont);
    DeleteObject(font);
    DeleteDC(dc);
}

void Letters::draw(Canvas& canvas, float left, float middle, const Colour& colour) const
{
    const float x0 = std::round(left), y0 = std::round(middle - height() / 2);
    canvas.paint({x0, y0, x0 + width(), y0 + height()}, [&](float x, float y) { return cover(x - x0, y - y0); }, [&](float, float) { return colour; });
}

float Letters::cover(float x, float y) const
{
    const int column = static_cast<int>(std::floor(x)), row = static_cast<int>(std::floor(y));
    return column >= 0 && column < m_width && row >= 0 && row < m_height ? m_cover[row * m_width + column] : 0;
}

Drawing drawName(const std::string& utf8, float scale)
{
    constexpr Colour kWhite{0.93f, 1, 0.98f}, kEdge{0.02f, 0.05f, 0.1f};
    const Letters letters(utf8, L"Arial", FW_BOLD, 24 * scale);
    const float edge = 2.2f * scale, margin = std::ceil(edge) + 1;
    Canvas canvas(letters.width() + 2 * margin, letters.height() + 2 * margin);
    // The edge: every pixel is as dark as the most covered one close by, less with the distance.
    const int reach = static_cast<int>(std::ceil(edge));
    canvas.paint({0, 0, letters.width() + 2 * margin, letters.height() + 2 * margin},
                 [&](float x, float y) {
                     float dark = 0;
                     for (int down = -reach; down <= reach; ++down)
                         for (int right = -reach; right <= reach; ++right)
                             if (const float share = 1.4f * (1 - std::hypot(static_cast<float>(right), static_cast<float>(down)) / (edge + 1)); share > dark)
                                 dark = std::max(dark, share * letters.cover(x - margin + static_cast<float>(right), y - margin + static_cast<float>(down)));
                     return 0.8f * std::min(dark, 1.0f);
                 },
                 [&](float, float) { return kEdge; });
    letters.draw(canvas, margin, margin + letters.height() / 2, kWhite);
    return canvas.finished();
}

} // namespace camera
