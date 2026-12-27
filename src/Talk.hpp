#pragma once
// What the plugins of the players in a race say to each other: how it goes through the game's own connection between them, and how often. That
// connection is the same in the players' own network and online, but online nothing is said: see kTripsOnline in Game.cpp. Whoever doesn't have
// the plugin doesn't notice anything of it.

#include "Others.hpp"

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <variant>
#include <vector>

namespace camera {

class Talk {
public:
    static constexpr std::uint8_t kKind = 0xC6; ///< of these messages, among those of the game

    /// Sends this to one of the others, by his number, or to all of them.
    using Send = std::function<void(std::span<const std::byte> message, std::optional<std::uint8_t> to)>;

    /// What there is to say from now on. Nothing: this player isn't in a race. `to`: the player on whose PC the car moves that is steered.
    void set(const std::optional<Report>& report, const std::optional<Steering>& steering = {}, std::uint8_t to = 0);
    /// Once per picture: says it when it is time.
    void step(float seconds, const Send& send);

    /// A message from another player. Nothing: it isn't one of these, or something in it can't be.
    struct Word {
        std::uint16_t count;
        std::variant<Report, Steering> what;
    };
    static std::optional<Word> understand(std::span<const std::byte> message);

private:
    static std::vector<std::byte> write(std::uint16_t count, const std::variant<Report, Steering>& what);

    std::optional<Report> m_report, m_last; ///< the one to say next, and the one that was said
    std::optional<Steering> m_steering;
    std::uint8_t m_to = 0;
    float m_sinceReport = 0, m_sinceSteering = 0, m_sinceChange = 0; ///< seconds
    std::uint16_t m_reports = 0, m_steerings = 0;
};

} // namespace camera
