#pragma once

#include "shellshock/physics/physics_world.hpp"

namespace shellshock::gameplay {

struct CharacterInput final {
    float move_forward{0.0F};
    float move_right{0.0F};
    bool sprint{false};
    bool jump_pressed{false};
};

struct CharacterTuning final {
    float walk_speed{4.5F};
    float sprint_speed{7.0F};
    float ground_response{12.0F};
    float air_control{0.25F};
    float jump_speed{5.5F};
};

class CharacterMotor final {
public:
    CharacterMotor(
        physics::PhysicsWorld& world,
        physics::BodyId body_id,
        CharacterTuning tuning = {});

    // Camera basis vectors are projected onto the ground plane, making
    // movement relative to the current gameplay camera direction.
    void update(
        const CharacterInput& input,
        const geometry::Vec3& camera_forward,
        const geometry::Vec3& camera_right,
        float fixed_delta_seconds);

    [[nodiscard]] physics::BodyId body_id() const noexcept { return body_id_; }

private:
    physics::PhysicsWorld* world_;
    physics::BodyId body_id_;
    CharacterTuning tuning_;
};

} // namespace shellshock::gameplay
