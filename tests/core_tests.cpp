#include "shellshock/core/version.hpp"
#include "shellshock/geometry/vec3.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs) {
    return std::fabs(lhs - rhs) < 1.0e-5F;
}

} // namespace

int main() {
    using shellshock::geometry::Vec3;

    expect(shellshock::core::engine_name() == "ShellShock AI", "engine name");
    expect(shellshock::core::engine_version() == "0.1.0", "engine version");

    const Vec3 a{1.0F, 2.0F, 3.0F};
    const Vec3 b{3.0F, 2.0F, 1.0F};
    expect(a + b == Vec3{4.0F, 4.0F, 4.0F}, "vector addition");
    expect(a - b == Vec3{-2.0F, 0.0F, 2.0F}, "vector subtraction");
    expect(near(a.dot(b), 10.0F), "dot product");
    expect(a.cross(b) == Vec3{-4.0F, 8.0F, -4.0F}, "cross product");
    expect(near(Vec3{3.0F, 0.0F, 4.0F}.length(), 5.0F), "vector length");
    expect(near(Vec3{0.0F, 3.0F, 4.0F}.normalized().length(), 1.0F),
           "normalization");

    std::cout << "All ShellShock foundation tests passed.\n";
    return EXIT_SUCCESS;
}
