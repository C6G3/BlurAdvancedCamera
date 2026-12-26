#include "Hint.hpp"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <optional>

namespace camera {
namespace {

struct Colour {
    float red = 0, green = 0, blue = 0;
};

// The game's own.
constexpr Colour kBlue{0.18f, 0.64f, 1}, kWhite{0.93f, 1, 0.98f}, kNight{0.055f, 0.095f, 0.15f}, kDeepNight{0.02f, 0.05f, 0.1f};
constexpr Colour kKeyTop{0.25f, 0.27f, 0.29f}, kKeyBottom{0.42f, 0.44f, 0.46f}, kKeyEdge{0.6f, 0.63f, 0.65f}, kBlack{0.04f, 0.05f, 0.06f};

// Sizes on a screen with 1080 lines.
constexpr float kTitleHigh = 34, kRowHigh = 32, kEnd = 9, kPadding = 18, kKeyHigh = 25, kBetweenKeys = 4, kBetweenColumns = 14, kFading = 46;

Colour mixed(const Colour& a, const Colour& b, float share)
{
    return {a.red + (b.red - a.red) * share, a.green + (b.green - a.green) * share, a.blue + (b.blue - a.blue) * share};
}

/// 0 below `from`, 1 above `to`, and soft in between.
float soft(float from, float to, float value)
{
    const float share = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
    return share * share * (3 - 2 * share);
}

struct Box {
    float left, top, right, bottom;

    Box larger(float by) const { return {left - by, top - by, right + by, bottom + by}; }
};

/// How far a point is from the edge of a box with round corners: less than 0 inside.
float distance(const Box& box, float radius, float x, float y)
{
    const float halfWidth = (box.right - box.left) / 2, halfHeight = (box.bottom - box.top) / 2;
    const float round = std::min({radius, halfWidth, halfHeight});
    const float outsideX = std::abs(x - (box.left + box.right) / 2) - halfWidth + round;
    const float outsideY = std::abs(y - (box.top + box.bottom) / 2) - halfHeight + round;
    return std::hypot(std::max(outsideX, 0.0f), std::max(outsideY, 0.0f)) + std::min(std::max(outsideX, outsideY), 0.0f) - round;
}

class Canvas {
public:
    Canvas(float width, float height) : m_width(static_cast<int>(std::ceil(width))), m_height(static_cast<int>(std::ceil(height))), m_pixels(m_width * m_height) {}

    /// Paints one colour over what is there. `cover` says for the middle of each pixel in `where` how much of it, 0 to 1.
    template <class Cover, class Paint>
    void paint(const Box& where, const Cover& cover, const Paint& paint)
    {
        const int right = std::min(m_width, static_cast<int>(std::ceil(where.right))), bottom = std::min(m_height, static_cast<int>(std::ceil(where.bottom)));
        for (int row = std::max(0, static_cast<int>(where.top)); row < bottom; ++row)
            for (int column = std::max(0, static_cast<int>(where.left)); column < right; ++column) {
                const float x = static_cast<float>(column) + 0.5f, y = static_cast<float>(row) + 0.5f;
                if (const float share = std::clamp(cover(x, y), 0.0f, 1.0f); share > 0)
                    lay(m_pixels[row * m_width + column], paint(x, y), share);
            }
    }

    void fill(const Box& box, float radius, const Colour& colour)
    {
        paint(box.larger(1), [&](float x, float y) { return 0.5f - distance(box, radius, x, y); }, [&](float, float) { return colour; });
    }

    Drawing finished() const
    {
        const auto byte = [](float value) { return static_cast<std::uint32_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255)); };
        Drawing drawing{m_width, m_height, {}};
        drawing.pixels.reserve(m_pixels.size());
        for (const Pixel& pixel : m_pixels)
            drawing.pixels.push_back(byte(pixel.solid) << 24 | byte(pixel.colour.red) << 16 | byte(pixel.colour.green) << 8 | byte(pixel.colour.blue));
        return drawing;
    }

private:
    struct Pixel {
        Colour colour; ///< multiplied with `solid`
        float solid = 0;
    };

    static void lay(Pixel& pixel, const Colour& colour, float share)
    {
        const float left = 1 - share;
        pixel.colour = {colour.red * share + pixel.colour.red * left, colour.green * share + pixel.colour.green * left,
                        colour.blue * share + pixel.colour.blue * left};
        pixel.solid = share + pixel.solid * left;
    }

    int m_width, m_height;
    std::vector<Pixel> m_pixels;
};

std::wstring wide(const std::string& text)
{
    std::wstring result(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), static_cast<int>(result.size()));
    return result;
}

/// Letters, as how much of each pixel they cover.
class Letters {
public:
    Letters(const std::string& utf8, const wchar_t* face, int weight, float height)
    {
        // Windows draws them four times as large; the average of 16 of its pixels gives soft and even edges.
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

    float width() const { return static_cast<float>(m_width); }

    /// With its middle at this height.
    void draw(Canvas& canvas, float left, float middle, const Colour& colour) const
    {
        const float x0 = std::round(left), y0 = std::round(middle - static_cast<float>(m_height) / 2);
        const Box where{x0, y0, x0 + static_cast<float>(m_width), y0 + static_cast<float>(m_height)};
        canvas.paint(where, [&](float x, float y) { return cover(x - x0, y - y0); }, [&](float, float) { return colour; });
    }

private:
    float cover(float x, float y) const
    {
        const int column = static_cast<int>(std::floor(x)), row = static_cast<int>(std::floor(y));
        return column >= 0 && column < m_width && row >= 0 && row < m_height ? m_cover[row * m_width + column] : 0;
    }

    static constexpr int kFine = 4;
    int m_width = 0, m_height = 0;
    std::vector<float> m_cover;
};

/// A key, or the mouse, as the game shows them in its menus.
class Symbol {
public:
    Symbol(const Hint::Press& press, float scale) : m_mouse(press.mouse), m_scale(scale)
    {
        if (m_mouse == Hint::Mouse::None)
            m_name.emplace(press.key, L"Arial", FW_BOLD, 13.5f * scale);
    }

    float width() const { return m_name ? std::max(kKeyHigh * m_scale, m_name->width() + 10 * m_scale) : 18 * m_scale; }

    void draw(Canvas& canvas, float left, float middle) const
    {
        const float half = kKeyHigh / 2 * m_scale;
        const Box all{left, middle - half, left + width(), middle + half};
        if (!m_name) {
            drawMouse(canvas, all);
            return;
        }
        drawBody(canvas, all, 4 * m_scale);
        m_name->draw(canvas, left + (width() - m_name->width()) / 2, middle - 0.5f * m_scale, kWhite);
    }

private:
    void drawBody(Canvas& canvas, const Box& box, float radius) const
    {
        canvas.fill(box, radius, kBlack);
        canvas.fill(box.larger(-1.2f * m_scale), radius - m_scale, kKeyEdge);
        const Box top = box.larger(-2.4f * m_scale);
        canvas.paint(top.larger(1), [&](float x, float y) { return 0.5f - distance(top, radius - 2 * m_scale, x, y); },
                     [&](float, float y) { return mixed(kKeyTop, kKeyBottom, soft(top.top, top.bottom, y)); });
    }

    /// Seen from above. What to use of it is white.
    void drawMouse(Canvas& canvas, const Box& body) const
    {
        const float s = m_scale, round = (body.right - body.left) / 2, middle = (body.left + body.right) / 2;
        const float waist = body.top + (body.bottom - body.top) * 0.45f;
        drawBody(canvas, body, round);
        const Box inside = body.larger(-2.4f * s);
        if (m_mouse == Hint::Mouse::Left || m_mouse == Hint::Mouse::Right) {
            const float way = m_mouse == Hint::Mouse::Right ? 1.0f : -1.0f;
            canvas.paint(body, [&](float x, float y) { return 0.5f - std::max({distance(inside, round - 2 * s, x, y), (middle - x) * way + 0.5f * s, y - waist}); },
                         [&](float, float) { return kWhite; });
        }
        const Box wheel{middle - 1.9f * s, body.top + 5 * s, middle + 1.9f * s, waist + 0.5f * s};
        canvas.fill(wheel.larger(s), 3 * s, kBlack);
        canvas.fill(wheel, 2 * s, m_mouse == Hint::Mouse::Wheel ? kWhite : kKeyEdge);
    }

    Hint::Mouse m_mouse;
    float m_scale;
    std::optional<Letters> m_name;
};

} // namespace

Drawing draw(const Hint& hint, float scale)
{
    struct Line {
        std::vector<Symbol> symbols;
        Letters text;
        float wide = 0; ///< all symbols together
    };
    const float between = kBetweenKeys * scale;
    std::vector<Line> lines;
    float symbols = 0, texts = 0, alone = 0;
    for (const Hint::Row& row : hint.rows) {
        Line line{{}, Letters(row.text, L"Arial", FW_BOLD, 17.5f * scale)};
        for (const Hint::Press& press : row.presses) {
            line.symbols.emplace_back(press, scale);
            line.wide += line.symbols.back().width() + (line.symbols.size() > 1 ? between : 0);
        }
        symbols = std::max(symbols, line.wide);
        float& widest = line.symbols.empty() ? alone : texts;
        widest = std::max(widest, line.text.width());
        lines.push_back(std::move(line));
    }
    const Letters title(hint.title, L"Arial Black", FW_HEAVY, 19 * scale);

    const float left = kPadding * scale, textLeft = left + symbols + kBetweenColumns * scale;
    const float titleHigh = kTitleHigh * scale, wide = std::max({textLeft + texts, left + alone, left + title.width()}) + kFading * scale;
    const Box all{0, 0, std::ceil(wide), std::ceil(titleHigh + (static_cast<float>(lines.size()) * kRowHigh + 2 * kEnd) * scale)};
    Canvas canvas(all.right, all.bottom);
    // As the box with the position: it has round corners on the left, and to the right it fades out.
    const Box shape{all.left, all.top, all.right + 100 * scale, all.bottom};
    canvas.paint(all,
                 [&](float x, float y) {
                     return std::clamp(0.5f - distance(shape, 18 * scale, x, y), 0.0f, 1.0f) * (y < titleHigh ? 0.88f : 0.74f) * (1 - soft(all.right - kFading * scale, all.right, x));
                 },
                 [&](float, float y) { return y < titleHigh ? kDeepNight : kNight; });
    title.draw(canvas, left, titleHigh / 2, kBlue);
    float middle = titleHigh + (kEnd + kRowHigh / 2) * scale;
    for (const Line& line : lines) {
        float x = left;
        for (const Symbol& symbol : line.symbols) {
            symbol.draw(canvas, x, middle);
            x += symbol.width() + between;
        }
        line.text.draw(canvas, line.symbols.empty() ? left : textLeft, middle, kWhite); // without a key it begins where the keys do
        middle += kRowHigh * scale;
    }
    return canvas.finished();
}

} // namespace camera
