#include "shellshock/world/environment.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace shellshock::world {
namespace {

constexpr float pi = 3.14159265358979323846F;
constexpr double two_pi = 6.28318530717958647692;

[[nodiscard]] bool valid_preset(WeatherPreset preset) noexcept {
    switch (preset) {
    case WeatherPreset::Clear:
    case WeatherPreset::Cloudy:
    case WeatherPreset::Rain:
    case WeatherPreset::Storm:
    case WeatherPreset::Fog:
        return true;
    }
    return false;
}

[[nodiscard]] float smoothstep(float value) noexcept {
    const float t = std::clamp(value, 0.0F, 1.0F);
    return t * t * (3.0F - 2.0F * t);
}

[[nodiscard]] float lerp(float from, float to, float alpha) noexcept {
    return from + (to - from) * alpha;
}

[[nodiscard]] geometry::Vec3 lerp(
    const geometry::Vec3& from,
    const geometry::Vec3& to,
    float alpha) noexcept {
    return from + (to - from) * alpha;
}

[[nodiscard]] WeatherProfile blend(
    const WeatherProfile& from,
    const WeatherProfile& to,
    float alpha) noexcept {
    return {
        lerp(from.cloud_coverage, to.cloud_coverage, alpha),
        lerp(from.precipitation, to.precipitation, alpha),
        lerp(from.fog_density, to.fog_density, alpha),
        lerp(from.wind_velocity, to.wind_velocity, alpha),
        lerp(from.visibility_distance, to.visibility_distance, alpha),
        lerp(from.sky_luminance, to.sky_luminance, alpha)
    };
}

} // namespace

WeatherSystem::WeatherSystem(WeatherPreset initial)
    : target_preset_(initial),
      start_profile_(profile_for(initial)),
      current_profile_(start_profile_),
      target_profile_(start_profile_) {}

WeatherProfile WeatherSystem::profile_for(WeatherPreset preset) {
    switch (preset) {
    case WeatherPreset::Clear:
        return {
            0.08F, 0.0F, 0.0F,
            {1.0F, 0.0F, 0.5F},
            24000.0F, 1.0F
        };
    case WeatherPreset::Cloudy:
        return {
            0.78F, 0.0F, 0.015F,
            {3.0F, 0.0F, 1.0F},
            15000.0F, 0.72F
        };
    case WeatherPreset::Rain:
        return {
            0.94F, 0.72F, 0.045F,
            {7.0F, 0.0F, 2.0F},
            5500.0F, 0.48F
        };
    case WeatherPreset::Storm:
        return {
            1.0F, 1.0F, 0.085F,
            {15.0F, 0.0F, 4.0F},
            2200.0F, 0.25F
        };
    case WeatherPreset::Fog:
        return {
            0.62F, 0.0F, 0.22F,
            {0.8F, 0.0F, 0.3F},
            420.0F, 0.55F
        };
    }
    throw std::invalid_argument("Unknown weather preset");
}

void WeatherSystem::set_weather(
    WeatherPreset preset,
    float transition_seconds) {
    if (!valid_preset(preset) ||
        !std::isfinite(transition_seconds) ||
        transition_seconds < 0.0F) {
        throw std::invalid_argument("Weather transition settings are invalid");
    }

    target_preset_ = preset;
    start_profile_ = current_profile_;
    target_profile_ = profile_for(preset);
    transition_duration_ = transition_seconds;
    transition_elapsed_ = 0.0F;

    if (transition_duration_ == 0.0F) {
        current_profile_ = target_profile_;
    }
}

void WeatherSystem::update(float delta_seconds) {
    if (!std::isfinite(delta_seconds) || delta_seconds < 0.0F) {
        throw std::invalid_argument("Weather update delta must be finite and non-negative");
    }
    if (transition_duration_ <= 0.0F ||
        transition_elapsed_ >= transition_duration_ ||
        delta_seconds == 0.0F) {
        return;
    }

    transition_elapsed_ =
        std::min(transition_elapsed_ + delta_seconds, transition_duration_);
    const float alpha = smoothstep(transition_elapsed_ / transition_duration_);
    current_profile_ = blend(start_profile_, target_profile_, alpha);

    if (transition_elapsed_ >= transition_duration_) {
        current_profile_ = target_profile_;
    }
}

WeatherSnapshot WeatherSystem::snapshot() const noexcept {
    const float alpha = transition_duration_ <= 0.0F
        ? 1.0F
        : smoothstep(transition_elapsed_ / transition_duration_);
    return {
        target_preset_,
        current_profile_,
        alpha,
        transition_duration_ > 0.0F &&
            transition_elapsed_ < transition_duration_
    };
}

SolarLighting evaluate_solar_lighting(
    const GameClock& clock,
    const WeatherProfile& weather) {
    if (!std::isfinite(weather.cloud_coverage) ||
        weather.cloud_coverage < 0.0F ||
        weather.cloud_coverage > 1.0F ||
        !std::isfinite(weather.sky_luminance) ||
        weather.sky_luminance < 0.0F ||
        !std::isfinite(weather.precipitation) ||
        weather.precipitation < 0.0F ||
        weather.precipitation > 1.0F ||
        !std::isfinite(weather.fog_density) ||
        weather.fog_density < 0.0F ||
        weather.fog_density > 1.0F ||
        weather.fog_density > 1.0F ||
        !std::isfinite(weather.visibility_distance) ||
        weather.visibility_distance <= 0.0F ||
        !std::isfinite(weather.wind_velocity.x) ||
        !std::isfinite(weather.wind_velocity.y) ||
        !std::isfinite(weather.wind_velocity.z)) {
        throw std::invalid_argument("Weather profile is invalid for solar evaluation");
    }

    const double phase =
        (clock.seconds_of_day() / GameClock::seconds_per_day) * two_pi -
        (static_cast<double>(pi) * 0.5);
    const float elevation = static_cast<float>(std::sin(phase));
    const float daylight = smoothstep((elevation + 0.03F) / 0.2F);

    geometry::Vec3 sun_direction{
        static_cast<float>(std::cos(phase)),
        elevation,
        0.0F
    };
    sun_direction = sun_direction.normalized();

    const float clear_sky_factor =
        (1.0F - weather.cloud_coverage * 0.68F) *
        (1.0F - weather.precipitation * 0.18F);
    const float sun_intensity =
        daylight * weather.sky_luminance * clear_sky_factor;

    return {
        sun_direction,
        daylight,
        geometry::Vec3{
            5.0F * sun_intensity,
            4.75F * sun_intensity,
            4.4F * sun_intensity
        },
        geometry::Vec3{
            0.045F + daylight * (0.22F * clear_sky_factor),
            0.055F + daylight * (0.24F * clear_sky_factor),
            0.08F + daylight * (0.28F * clear_sky_factor)
        }
    };
}

EnvironmentSnapshot WorldEnvironment::sample(const GameClock& clock) const {
    const WeatherSnapshot weather_snapshot = weather_.snapshot();
    return {
        weather_snapshot,
        evaluate_solar_lighting(clock, weather_snapshot.profile)
    };
}

} // namespace shellshock::world
