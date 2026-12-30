#include "shellshock/world/environment.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

using shellshock::world::GameClock;
using shellshock::world::WeatherPreset;
using shellshock::world::WeatherSystem;
using shellshock::world::WorldEnvironment;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-3F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

void test_weather_transition_blends_profile_values() {
    WeatherSystem weather{WeatherPreset::Clear};
    const auto clear = weather.snapshot();
    expect(near(clear.profile.precipitation, 0.0F),
           "clear weather starts without precipitation");

    weather.set_weather(WeatherPreset::Rain, 10.0F);
    expect(weather.snapshot().transitioning,
           "weather change begins a transition");

    weather.update(5.0F);
    const auto halfway = weather.snapshot();
    expect(halfway.transitioning &&
               halfway.profile.precipitation > 0.2F &&
               halfway.profile.precipitation < 0.6F,
           "weather profile interpolates smoothly at the transition midpoint");

    weather.update(5.0F);
    const auto rain = weather.snapshot();
    expect(!rain.transitioning &&
               rain.target_preset == WeatherPreset::Rain &&
               near(rain.profile.precipitation, WeatherSystem::profile_for(
                   WeatherPreset::Rain).precipitation),
           "weather transition reaches its target profile");
}

void test_weather_transition_can_be_interrupted() {
    WeatherSystem weather;
    weather.set_weather(WeatherPreset::Storm, 20.0F);
    weather.update(5.0F);
    const float prior_precipitation = weather.snapshot().profile.precipitation;

    weather.set_weather(WeatherPreset::Fog, 5.0F);
    expect(near(weather.snapshot().profile.precipitation, prior_precipitation),
           "interrupted transition starts from the current blended profile");
    weather.update(5.0F);

    const auto fog = weather.snapshot();
    expect(!fog.transitioning &&
               fog.target_preset == WeatherPreset::Fog &&
               near(fog.profile.fog_density,
                    WeatherSystem::profile_for(WeatherPreset::Fog).fog_density),
           "interrupted transition reaches its new target");
}

void test_solar_lighting_tracks_day_and_night() {
    GameClock clock{12.0 * 3600.0};
    const auto clear = WeatherSystem::profile_for(WeatherPreset::Clear);
    const auto noon = shellshock::world::evaluate_solar_lighting(clock, clear);

    clock.set_time_of_day(0.0);
    const auto midnight = shellshock::world::evaluate_solar_lighting(clock, clear);

    expect(noon.daylight_factor > 0.95F &&
               noon.sun_radiance.x > midnight.sun_radiance.x,
           "noon produces stronger solar light than midnight");
    expect(noon.ambient_radiance.x > 0.0F &&
               midnight.ambient_radiance.x > 0.0F,
           "ambient environment remains present through day and night");
}

void test_weather_reduces_sun_and_visibility() {
    const auto clear = WeatherSystem::profile_for(WeatherPreset::Clear);
    const auto storm = WeatherSystem::profile_for(WeatherPreset::Storm);
    GameClock noon{12.0 * 3600.0};

    const auto clear_light =
        shellshock::world::evaluate_solar_lighting(noon, clear);
    const auto storm_light =
        shellshock::world::evaluate_solar_lighting(noon, storm);

    expect(clear_light.sun_radiance.x > storm_light.sun_radiance.x,
           "storm clouds reduce direct solar lighting");
    expect(storm.visibility_distance < clear.visibility_distance &&
               storm.wind_velocity.length() > clear.wind_velocity.length(),
           "storm profile lowers visibility and increases wind");
}

void test_world_environment_combines_weather_and_solar_state() {
    WorldEnvironment environment;
    GameClock clock{18.0 * 3600.0};
    environment.set_weather(WeatherPreset::Cloudy, 0.0F);
    const auto snapshot = environment.sample(clock);

    expect(snapshot.weather.target_preset == WeatherPreset::Cloudy &&
               snapshot.solar.daylight_factor < 0.2F,
           "environment snapshot combines the weather and evening solar state");
}

void test_weather_rejects_invalid_inputs() {
    WeatherSystem weather;
    bool rejected_preset = false;
    try {
        weather.set_weather(static_cast<WeatherPreset>(255U), 1.0F);
    } catch (const std::invalid_argument&) {
        rejected_preset = true;
    }
    expect(rejected_preset, "unknown weather preset is rejected");

    bool rejected_delta = false;
    try {
        weather.update(-0.1F);
    } catch (const std::invalid_argument&) {
        rejected_delta = true;
    }
    expect(rejected_delta, "negative weather update delta is rejected");
}

} // namespace

int main() {
    test_weather_transition_blends_profile_values();
    test_weather_transition_can_be_interrupted();
    test_solar_lighting_tracks_day_and_night();
    test_weather_reduces_sun_and_visibility();
    test_world_environment_combines_weather_and_solar_state();
    test_weather_rejects_invalid_inputs();

    std::cout << "All ShellShock environment tests passed.\n";
    return EXIT_SUCCESS;
}
