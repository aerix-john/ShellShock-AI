#include "shellshock/arena/race_course.hpp"
#include "shellshock/arena/race_session.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using shellshock::arena::CheckpointGate;
using shellshock::arena::RaceCourse;
using shellshock::arena::RaceProgress;
using shellshock::geometry::Vec3;

void expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool near(float lhs, float rhs, float tolerance = 1.0e-4F) {
    return std::fabs(lhs - rhs) <= tolerance;
}

void test_checkpoint_order_and_lap_timing() {
    RaceCourse course{
        {
            {{1.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}, 1.5F},
            {{3.0F, 0.0F, 0.0F}, {4.0F, 0.0F, 0.0F}, 1.5F}
        },
        1U
    };
    RaceProgress progress;

    course.update(progress, {0.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}, 1.0F);
    expect(progress.next_checkpoint == 1U && progress.completed_laps == 0U,
           "first forward gate advances checkpoint order");

    course.update(progress, {2.0F, 0.0F, 0.0F}, {4.0F, 0.0F, 0.0F}, 1.0F);
    expect(progress.finished && progress.completed_laps == 1U,
           "final gate completes the configured race");
    expect(near(progress.best_lap_seconds, 1.5F),
           "lap time uses the interpolated gate crossing fraction");
    expect(near(progress.race_elapsed_seconds, 2.0F),
           "race clock records full simulation time");
}

void test_gate_requires_forward_crossing() {
    RaceCourse course{
        {{{1.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, 1.0F}},
        1U
    };
    RaceProgress progress;

    course.update(progress, {2.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F}, 0.1F);
    expect(progress.next_checkpoint == 0U,
           "crossing a gate backwards does not count");

    course.update(progress, {0.0F, 2.0F, 0.0F}, {2.0F, 2.0F, 0.0F}, 0.1F);
    expect(progress.next_checkpoint == 0U,
           "crossing outside the checkpoint opening does not count");

    course.update(progress, {0.0F, 0.5F, 0.0F}, {2.0F, 0.5F, 0.0F}, 0.1F);
    expect(progress.finished,
           "crossing forward inside the checkpoint opening counts");
}

void test_multiple_laps_reset_progress_and_track_best() {
    RaceCourse course{
        {
            {{1.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, 2.0F},
            {{3.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, 2.0F}
        },
        2U
    };
    RaceProgress progress;

    course.update(progress, {0.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}, 1.0F);
    course.update(progress, {2.0F, 0.0F, 0.0F}, {4.0F, 0.0F, 0.0F}, 1.0F);
    expect(progress.completed_laps == 1U && progress.next_checkpoint == 0U,
           "finishing a lap resets the next checkpoint");
    expect(near(progress.current_lap_seconds, 0.5F),
           "time after the finish crossing carries into the next lap");

    course.update(progress, {0.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}, 1.0F);
    course.update(progress, {2.0F, 0.0F, 0.0F}, {4.0F, 0.0F, 0.0F}, 1.0F);
    expect(progress.finished && progress.completed_laps == 2U,
           "race finishes after the target number of laps");
    expect(near(progress.best_lap_seconds, 1.5F),
           "best lap is updated from completed lap times");
}

void test_multi_participant_leaderboard_orders_finish_times() {
    RaceCourse course{
        {{{1.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, 2.0F}},
        1U
    };
    shellshock::arena::RaceSession session{std::move(course)};

    const auto slower = session.register_participant({0.0F, 0.0F, 0.0F});
    const auto faster = session.register_participant({0.0F, 0.0F, 0.0F});
    const auto unfinished = session.register_participant({0.0F, 0.0F, 0.0F});

    session.update_participant(slower, {2.0F, 0.0F, 0.0F}, 1.0F);
    session.update_participant(faster, {2.0F, 0.0F, 0.0F}, 0.5F);
    session.update_participant(unfinished, {0.5F, 0.0F, 0.0F}, 0.5F);

    auto board = session.leaderboard();
    expect(board.size() == 3U, "leaderboard includes every registered participant");
    expect(board[0].participant_id == faster && board[0].rank == 1U,
           "lower finish time ranks first");
    expect(board[1].participant_id == slower && board[1].rank == 2U,
           "slower finisher ranks behind faster finisher");
    expect(board[2].participant_id == unfinished && !board[2].finished,
           "unfinished racers rank below finishers");
    expect(!session.all_finished(), "session remains active while a racer is unfinished");

    session.update_participant(unfinished, {2.0F, 0.0F, 0.0F}, 0.5F);
    expect(session.all_finished(), "session completes when all racers finish");
}

void test_unfinished_leaderboard_uses_course_progress() {
    RaceCourse course{
        {
            {{1.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, 1.0F},
            {{3.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, 1.0F}
        },
        2U
    };
    shellshock::arena::RaceSession session{std::move(course)};
    const auto at_start = session.register_participant({0.0F, 0.0F, 0.0F});
    const auto one_gate_ahead = session.register_participant({0.0F, 0.0F, 0.0F});

    session.update_participant(at_start, {0.5F, 0.0F, 0.0F}, 0.1F);
    session.update_participant(one_gate_ahead, {2.0F, 0.0F, 0.0F}, 0.1F);

    const auto board = session.leaderboard();
    expect(board.front().participant_id == one_gate_ahead,
           "unfinished leaderboard orders by checkpoint progress");
}

void test_invalid_participant_ids_are_rejected() {
    RaceCourse course{
        {{{1.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, 1.0F}},
        1U
    };
    shellshock::arena::RaceSession session{std::move(course)};

    bool rejected = false;
    try {
        (void)session.progress(99U);
    } catch (const std::out_of_range&) {
        rejected = true;
    }
    expect(rejected, "unknown participant IDs are rejected");
}

void test_invalid_course_and_update_inputs_are_rejected() {
    bool rejected_empty = false;
    try {
        RaceCourse course{{}, 1U};
        (void)course;
    } catch (const std::invalid_argument&) {
        rejected_empty = true;
    }
    expect(rejected_empty, "empty checkpoint list is rejected");

    bool rejected_normal = false;
    try {
        RaceCourse course{{{{0.0F, 0.0F, 0.0F}, {}, 1.0F}}, 1U};
        (void)course;
    } catch (const std::invalid_argument&) {
        rejected_normal = true;
    }
    expect(rejected_normal, "zero checkpoint normal is rejected");

    RaceCourse course{
        {{{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, 1.0F}},
        1U
    };
    RaceProgress progress;
    bool rejected_delta = false;
    try {
        course.update(progress, {}, {1.0F, 0.0F, 0.0F}, 0.0F);
    } catch (const std::invalid_argument&) {
        rejected_delta = true;
    }
    expect(rejected_delta, "zero race update delta is rejected");
}

} // namespace

int main() {
    test_checkpoint_order_and_lap_timing();
    test_gate_requires_forward_crossing();
    test_multiple_laps_reset_progress_and_track_best();
    test_invalid_course_and_update_inputs_are_rejected();
    test_multi_participant_leaderboard_orders_finish_times();
    test_unfinished_leaderboard_uses_course_progress();
    test_invalid_participant_ids_are_rejected();

    std::cout << "All ShellShock Arena tests passed.\n";
    return EXIT_SUCCESS;
}
