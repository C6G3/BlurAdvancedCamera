#include "Talk.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace camera {
namespace {

constexpr std::array<char, 3> kMark{'B', 'A', 'C'};
constexpr std::uint8_t kVersion = 1; ///< who says something of another version isn't understood
enum class What : std::uint8_t { Report, Steering };
enum Flags : std::uint8_t { kLends = 1, kOnFace = 2 };

// Seconds between two of them. On foot a player is somewhere else all the time; otherwise it is only a reminder, but news come several times, so
// that they don't get lost.
constexpr float kOnFoot = 1.0f / 15, kReminder = 1, kNews = 0.1f, kNewsFor = 0.5f, kSteers = 1.0f / 30;
constexpr float kFarthest = 1e5f, kFastest = 200; ///< metres and metres per second: more than any track has, and any walker

class Writer {
public:
    template <class T>
    void put(const T& value)
    {
        static_assert(std::is_trivially_copyable_v<T>);
        const auto* bytes = reinterpret_cast<const std::byte*>(&value);
        m_bytes.insert(m_bytes.end(), bytes, bytes + sizeof(T));
    }
    std::vector<std::byte> take() { return std::move(m_bytes); }

private:
    std::vector<std::byte> m_bytes;
};

/// It comes from somebody one may not know: whatever isn't there is 0, and whatever can't be spoils it all.
class Reader {
public:
    explicit Reader(std::span<const std::byte> bytes) : m_bytes(bytes) {}

    template <class T>
    std::remove_const_t<T> get()
    {
        std::remove_const_t<T> value{};
        if (m_bytes.size() < sizeof(T)) {
            m_isGood = false;
            return value;
        }
        std::memcpy(&value, m_bytes.data(), sizeof(T));
        m_bytes = m_bytes.subspan(sizeof(T));
        return value;
    }
    float number(float least, float most)
    {
        const auto value = get<float>();
        m_isGood = m_isGood && value >= least && value <= most; // also false for what isn't a number at all
        return m_isGood ? value : 0;
    }
    Vec3 place(float most)
    {
        Vec3 value;
        for (float* part : {&value.x, &value.y, &value.z})
            *part = number(-most, most);
        return value;
    }
    template <class T>
    T oneOf(T last)
    {
        const auto value = get<std::uint8_t>();
        m_isGood = m_isGood && value <= static_cast<std::uint8_t>(last);
        return m_isGood ? static_cast<T>(value) : T{};
    }
    bool isGood() const { return m_isGood; }

private:
    std::span<const std::byte> m_bytes;
    bool m_isGood = true;
};

bool isNews(const Report& now, const Report& before)
{
    return now.place != before.place || now.seat != before.seat || now.car != before.car || now.lends != before.lends;
}

} // namespace

void Talk::set(const std::optional<Report>& report, const std::optional<Steering>& steering, std::uint8_t to)
{
    m_report = report;
    m_steering = steering;
    m_to = to;
}

void Talk::step(float seconds, const Send& send)
{
    m_sinceReport += seconds;
    m_sinceSteering += seconds;
    m_sinceChange += seconds;
    if (!m_report) {
        m_last.reset();
        return;
    }
    if (!m_last || isNews(*m_report, *m_last)) {
        m_sinceChange = 0;
        m_sinceReport = kReminder;
    }
    const float pause = m_report->place == Place::Foot ? kOnFoot : m_sinceChange < kNewsFor ? kNews : kReminder;
    if (m_sinceReport >= pause) {
        m_sinceReport = 0;
        m_last = m_report;
        send(write(++m_reports, *m_report), std::nullopt);
    }
    if (m_steering && m_sinceSteering >= kSteers) {
        m_sinceSteering = 0;
        send(write(++m_steerings, *m_steering), m_to);
    }
}

std::vector<std::byte> Talk::write(std::uint16_t count, const std::variant<Report, Steering>& what)
{
    Writer out;
    out.put(kMark);
    out.put(kVersion);
    out.put(count);
    if (const auto* steering = std::get_if<Steering>(&what)) {
        out.put(What::Steering);
        out.put(steering->car);
        out.put(steering->handbrake);
        for (const float value : {steering->throttle, steering->brake, steering->steering, steering->lean})
            out.put(value);
        return out.take();
    }
    const Report& report = std::get<Report>(what);
    out.put(What::Report);
    out.put(report.place);
    out.put(report.seat);
    out.put(report.car);
    out.put(static_cast<std::uint8_t>((report.lends ? kLends : 0) | (report.movement.onFace ? kOnFace : 0)));
    if (report.place != Place::Foot)
        return out.take();
    const Movement& movement = report.movement;
    for (const float value : {report.at.x, report.at.y, report.at.z, report.velocity.x, report.velocity.y, report.velocity.z, report.yaw, report.steps, movement.time,
                              movement.phase, movement.speed, movement.crouch, movement.air, movement.dip, movement.turning, movement.lookRight, movement.lookUp, movement.down})
        out.put(value);
    return out.take();
}

std::optional<Talk::Word> Talk::understand(std::span<const std::byte> message)
{
    Reader in(message);
    if (in.get<decltype(kMark)>() != kMark || in.get<std::uint8_t>() != kVersion)
        return std::nullopt;
    Word word{in.get<std::uint16_t>(), {}};
    if (in.oneOf(What::Steering) == What::Steering) {
        Steering steering;
        steering.car = in.get<std::uint8_t>();
        steering.handbrake = in.get<std::uint8_t>() != 0;
        steering.throttle = in.number(0, 1);
        steering.brake = in.number(0, 1);
        steering.steering = in.number(-1, 1);
        steering.lean = in.number(-1, 1);
        word.what = steering;
        return in.isGood() ? std::optional(word) : std::nullopt;
    }
    Report report;
    report.place = in.oneOf(Place::Foot);
    report.seat = in.oneOf(Seat::RearLeft);
    report.car = in.get<std::uint8_t>();
    const auto flags = in.get<std::uint8_t>();
    report.lends = (flags & kLends) != 0;
    if (in.isGood() && report.place == Place::Foot) {
        Movement& movement = report.movement;
        report.at = in.place(kFarthest);
        report.velocity = in.place(kFastest);
        report.yaw = in.number(-4, 4);
        report.steps = in.number(-20, 20);
        movement.time = in.number(0, 1e7f);
        movement.phase = in.number(-1, 2);
        movement.speed = in.number(0, kFastest);
        movement.crouch = in.number(0, 1);
        movement.air = in.number(0, 1);
        movement.dip = in.number(-1, 1);
        movement.turning = in.number(-1e3f, 1e3f);
        movement.lookRight = in.number(-4, 4);
        movement.lookUp = in.number(-4, 4);
        movement.down = in.number(0, 1);
        movement.onFace = (flags & kOnFace) != 0;
    }
    word.what = report;
    return in.isGood() ? std::optional(word) : std::nullopt;
}

} // namespace camera
