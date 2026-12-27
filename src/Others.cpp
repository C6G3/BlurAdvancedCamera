#include "Others.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace camera {
namespace {

constexpr float kForgets = 4;       ///< seconds without a word: then he is where the game has him
constexpr float kLetsGo = 0.5f;     ///< ... and then nobody steers the car
constexpr float kGoesOn = 0.3f;     ///< seconds: so long he goes on as he did, until the next word comes
constexpr float kTooFar = 4;        ///< metres: there he is at once, and doesn't slide there
constexpr float kCatchesUp = 0.12f; ///< seconds, about, until he is where he should be

} // namespace

/// The counts begin again at 0 after 65535, and also when he has started the game anew.
bool Others::isLate(std::uint16_t count, std::uint16_t last, float since)
{
    return since < kForgets && static_cast<std::int16_t>(count - last) <= 0;
}

void Others::hear(std::uint8_t player, std::uint16_t count, const Report& report)
{
    const std::lock_guard lock(m_mutex);
    if (player >= m_heard.size())
        return;
    Heard& heard = m_heard[player];
    if (heard.report && isLate(count, heard.reports, heard.sinceReport))
        return;
    heard.report = report;
    heard.reports = count;
    heard.sinceReport = 0;
    heard.isNew = true;
}

void Others::hear(std::uint8_t player, std::uint16_t count, const Steering& steering)
{
    const std::lock_guard lock(m_mutex);
    if (player >= m_heard.size())
        return;
    Heard& heard = m_heard[player];
    if (heard.steering && isLate(count, heard.steerings, heard.sinceSteering))
        return;
    heard.steering = steering;
    heard.steerings = count;
    heard.sinceSteering = 0;
}

void Others::update(float seconds, const Self& self, const std::vector<Known>& known)
{
    m_self = self;
    std::vector<One> before = std::move(m_all);
    m_all.clear();
    const std::lock_guard lock(m_mutex);
    for (const Known& player : known) {
        if (player.number >= m_heard.size())
            continue;
        const auto old = std::ranges::find(before, player.number, &One::number);
        One one = old != before.end() ? std::move(*old) : One{};
        static_cast<Known&>(one) = player;
        Heard& heard = m_heard[player.number];
        const bool isNew = std::exchange(heard.isNew, false), wasOnFoot = one.isOnFoot();
        heard.sinceReport += isNew ? 0 : seconds;
        heard.sinceSteering += seconds;
        one.isHeard = heard.report && heard.sinceReport < kForgets;
        if (one.isHeard) {
            one.said = *heard.report;
            if (one.isOnFoot())
                soften(one, heard, seconds, !wasOnFoot);
        }
        m_all.push_back(std::move(one));
    }
    m_guests.fill(std::nullopt);
    for (const One& one : m_all)
        if (one.isOut() && one.said.place == Place::Wheel && one.said.car < m_guests.size())
            m_guests[one.said.car] = guestAt(one.said.car)->number;
}

/// Between two words he goes on the way he went, and what the next one says differently comes softly.
void Others::soften(One& one, const Heard& heard, float seconds, bool isNew)
{
    const Report& said = one.said;
    const float goesOn = std::min(heard.sinceReport, kGoesOn), share = follow(seconds, kCatchesUp);
    const Vec3 at = said.at + said.velocity * goesOn;
    if (isNew || length(at - one.at) > kTooFar) {
        one.at = at;
        one.velocity = said.velocity;
        one.yaw = said.yaw;
        one.movement = said.movement;
        return;
    }
    const bool goes = heard.sinceReport < kGoesOn;
    one.velocity = one.velocity + ((goes ? said.velocity : Vec3{}) - one.velocity) * follow(seconds, 0.07f);
    one.at = one.at + one.velocity * seconds;
    one.at = one.at + (at - one.at) * share;
    one.yaw = wrapped(one.yaw + wrapped(said.yaw - one.yaw) * follow(seconds, 0.08f));

    Movement& now = one.movement;
    const Movement& next = said.movement;
    const float phase = next.phase + said.steps * goesOn;
    now.phase += goes ? said.steps * seconds : 0;
    now.phase += std::remainder(phase - now.phase, 1.0f) * share;
    now.phase -= std::floor(now.phase);
    now.time += seconds;
    now.onFace = next.onFace;
    const float quickly = follow(seconds, 0.06f);
    for (float Movement::*part : {&Movement::speed, &Movement::crouch, &Movement::air, &Movement::dip, &Movement::turning, &Movement::lookRight, &Movement::lookUp,
                                  &Movement::down})
        now.*part += (next.*part - now.*part) * quickly;
}

void Others::forget()
{
    m_all.clear();
    const std::lock_guard lock(m_mutex);
    m_heard.fill({});
    m_guests.fill(std::nullopt);
}

const Others::One* Others::player(std::uint8_t number) const
{
    const auto found = std::ranges::find(m_all, number, &One::number);
    return found != m_all.end() ? &*found : nullptr;
}

const Others::One* Others::guestAt(std::uint8_t car) const
{
    const One* first = nullptr;
    for (const One& one : m_all)
        if (one.isIn(car) && one.said.place == Place::Wheel && (first == nullptr || one.number < first->number))
            first = &one;
    return first;
}

bool Others::mayDrive(std::uint8_t car, std::optional<std::uint8_t> mover) const
{
    if (car == m_self.number)
        return true;
    const One* guest = guestAt(car);
    if (guest != nullptr && (m_self.drives != car || guest->number < m_self.number))
        return false;
    if (mover) {
        const One* his = player(*mover);
        return *mover == m_self.number || (his != nullptr && his->isHeard);
    }
    const One* owner = player(car);
    return owner != nullptr && owner->isOut() && owner->said.lends;
}

Seat Others::seatOf(const One& one) const
{
    if (one.said.place != Place::Wheel)
        return one.said.seat;
    const std::uint8_t car = one.said.car;
    const One* owner = player(car);
    const bool isBack = car == m_self.number ? m_self.drives == car : owner != nullptr && !owner->isOut();
    const bool isMine = m_self.drives == car && m_self.number < one.number; // two have taken it at the same moment
    return isBack || isMine || guestAt(car) != &one ? Seat::Front : Seat::Wheel;
}

Others::Wheel Others::wheelOf(std::uint8_t car) const
{
    const std::lock_guard lock(m_mutex);
    const std::optional<std::uint8_t> guest = car < m_guests.size() ? m_guests[car] : std::nullopt;
    if (!guest)
        return {};
    const Heard& heard = m_heard[*guest];
    const bool steers = heard.steering && heard.steering->car == car && heard.sinceSteering < kLetsGo;
    return {true, steers ? heard.steering : std::nullopt};
}

} // namespace camera
