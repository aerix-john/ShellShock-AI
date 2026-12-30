#pragma once

#include "shellshock/geometry/vec3.hpp"
#include "shellshock/world/world.hpp"

namespace shellshock::world {

enum class WeatherPreset : std::uint8_t {
    Clear,
    Cloudy,
    Rain,
    Storm,
    Fog
};

struct WeatherProfile final {
    float cloud_coverage{0.1F};
    float precipitation{0.0F};
    float fog_density{0.0F};
    geometry::Vec3 wind_velocity{1.0F, 0.0F, 0.0F};
    float visibility_distance{20000.0F};
    float sky_luminance{1.0F};
};

struct WeatherSnapshot final {
    WeatherPreset target_preset{WeatherPreset::Clear};
    WeatherProfile profile{};
    float transition_alpha{1.0F};
    bool transitioning{false};
};

struct SolarLighting final {
    geometry::Vec3 direction_to_sun{1.0F, 0.0F, 0.0F};
    float daylight_factor{0.0F};
    geometry::Vec3 sun_radiance{};
    geometry::Vec3 ambient_radiance{};
};

struct EnvironmentSnapshot final {
    WeatherSnapshot weather{};
    SolarLighting solar{};
};

class WeatherSystem final {
public:
    explicit WeatherSystem(WeatherPreset initial = WeatherPreset::Clear);

    void set_weather(WeatherPreset preset, float transition_seconds = 10.0F);
    void update(float delta_seconds);

    [[nodiscard]] WeatherSnapshot snapshot() const noexcept;
    [[nodiscard]] WeatherPreset target_preset() const noexcept {
        return target_preset_;
    }

    [[nodiscard]] static WeatherProfile profile_for(WeatherPreset preset);

private:
    WeatherPreset target_preset_;
    WeatherProfile start_profile_;
    WeatherProfile current_profile_;
    WeatherProfile target_profile_;
    float transition_duration_{0.0F};
    float transition_elapsed_{0.0F};
};

[[nodiscard]] SolarLighting evaluate_solar_lighting(
    const GameClock& clock,
    const WeatherProfile& weather);

class WorldEnvironment final {
public:
    explicit WorldEnvironment(WeatherPreset initial_weather = WeatherPreset::Clear)
        : weather_(initial_weather) {}

    void set_weather(WeatherPreset preset, float transition_seconds = 10.0F) {
        weather_.set_weather(preset, transition_seconds);
    }
    void update(float delta_seconds) { weather_.update(delta_seconds); }

    [[nodiscard]] EnvironmentSnapshot sample(const GameClock& clock) const;
    [[nodiscard]] const WeatherSystem& weather() const noexcept { return weather_; }

private:
    WeatherSystem weather_;
};

} // namespace shellshock::world
