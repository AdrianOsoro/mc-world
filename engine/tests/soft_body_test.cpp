// Cloth and jelly against formulas: how far they stretch, sag and sink, how fast a sheet falls through air, and that nobody gets a push from nowhere.
// Then what games need of them: they carry, hold, sleep and wake, let no corner through, and end the same on any number of threads.
#include "engine/rigid/soft/soft_plans.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <memory>
#include <numbers>
#include <print>
#include <stdexcept>
#include <vector>

#include "engine/base/jobs.hpp"
#include "engine/rigid/shapes/ground.hpp"
#include "engine/tests/check.hpp"
#include "engine/tests/dice.hpp"
#include "engine/tests/parts.hpp"

using namespace engine;
using namespace engine::rigid;

namespace {

constexpr float kStep = 1.0f / 60, kGravity = 9.81f, kHalfPi = std::numbers::pi_v<float> / 2;

bool near(double got, double wanted, double part) { return std::abs(got - wanted) <= part * std::abs(wanted); }
BodyId put(World& world, const Solid& solid, Place at, float density, Quat turn = {}) {
    Setup s;
    s.solid = solid, s.where = {at, turn}, s.density = density;
    return world.add(s);
}
BodyId floor(World& world) { return put(world, {.half = {20, 0.5f, 20}}, {0, -0.5, 0}, 0); }
void run(World& world, SoftBody& soft, float seconds, Vec3 wind = {}) {
    for (int i = 0; i < static_cast<int>(seconds / kStep + 0.5f); ++i) {
        soft.act(world, kStep, wind);
        world.step(kStep);
    }
}
Vec3 momentum(const SoftBody& soft) {
    Vec3 all;
    for (std::size_t i = 0; i < soft.points().size(); ++i) {
        all = all + soft.speeds()[i] * soft.plan().weighs[i];
    }
    return all;
}
double middle(const SoftBody& soft) {  // its height, by weight
    double all = 0, weighs = 0;
    for (std::uint32_t i = 0; i < soft.points().size(); ++i) {
        all += soft.at(i).y * static_cast<double>(soft.plan().weighs[i]), weighs += static_cast<double>(soft.plan().weighs[i]);
    }
    return all / weighs;
}

void test_stretches() {
    // A cloth hangs by its upper edge and gets longer under its own weight: by half of (weight of a square metre) (length)^2 / stiffness.
    World world;
    SoftPlan plan = cloth({.wide = 1, .high = 2, .across = 10, .down = 20, .weighs = 0.5f, .stiff = 200, .slants = 0.03f});
    plan.air = 0, plan.brakes = 0.1f;
    SoftBody hangs(plan, {{0, 5, 0}, {}});
    for (std::uint32_t i = 0; i <= 10; ++i) {
        hangs.hold(i);
    }
    run(world, hangs, 7);
    double low = 0;
    for (std::uint32_t i = 0; i <= 10; ++i) {
        low += (hangs.at(i).y - hangs.at(220 + i).y) / 11;
    }
    const double longer = low - 2, wanted = 0.5 * static_cast<double>(0.5f * kGravity) * 4 / 200;
    std::println("a hanging cloth gets {:.1f} mm longer, by the formula {:.1f}", longer * 1000, wanted * 1000);
    CHECK(near(longer, wanted, 0.08));
    // A bar of rubber the same way, and squeezed by a third: half of (density) (gravity) (length)^2 / (Young's modulus).
    for (const int fine : {2, 3}) {
        SoftPlan rubber = soft_box({0.1f, 0.5f, 0.1f}, {fine, 5 * fine, fine}, 1000, 1e5f);
        rubber.brakes = 0.05f;
        SoftBody bar(rubber, {{0, 5, 0}, {}});
        for (std::uint32_t i = 0; i < rubber.points.size(); ++i) {
            if (rubber.points[i].y > 0.499f) {
                bar.hold(i);
            }
        }
        run(world, bar, 6);
        double end = 0;
        int many = 0;
        for (std::uint32_t i = 0; i < rubber.points.size(); ++i) {
            if (rubber.points[i].y < -0.499f) {
                end += bar.at(i).y, ++many;
            }
        }
        const double sinks = 4.5 - end / many, by_formula = 0.5 * 1000 * static_cast<double>(kGravity) / 1e5;
        std::println("a hanging bar of rubber in {} pieces: {:.1f} mm, by the formula {:.1f}; its volume {:.4f}", rubber.pieces.size(), sinks * 1000, by_formula * 1000, bar.volume() / 0.04f);
        CHECK(near(sinks, by_formula, 0.08) && near(bar.volume(), 0.04, 0.02) && bar.asleep());
    }
}

void test_bends() {
    // A strip of stiff canvas sticks out level over an edge and bends: weight of a square metre, times length^4, by 8 times what it holds.
    World world;
    ClothPlan strip{.wide = 0.12f, .high = 0.1f, .across = 6, .down = 5, .weighs = 0.3f, .stiff = 5000, .bends = 0.004f};
    SoftPlan plan = cloth(strip);
    plan.air = 0;
    SoftBody canvas(plan, {{0, 5, 0}, turn_about({1, 0, 0}, -kHalfPi)});
    for (std::uint32_t row = 0; row <= 5; ++row) {
        canvas.hold(row * 7), canvas.hold(row * 7 + 1);
    }
    run(world, canvas, 5);
    const double sinks = 5 - canvas.at(2 * 7 + 6).y, out = 0.12 * 5.5 / 6, wanted = static_cast<double>(0.3f * kGravity) * std::pow(out, 4) / (8 * 0.004);
    std::println("a strip of canvas hangs down by {:.2f} mm, by the formula {:.2f}", sinks * 1000, wanted * 1000);
    CHECK(near(sinks, wanted, 0.25));  // its cells are a sixth of its length
}

void test_falls() {
    // Without air it falls like anything else, keeps its volume and its momentum, whatever it does inside.
    World world;
    SoftBody jelly(soft_ball(0.5f, 6, 500, 2e4f), {{0, 1000, 0}, {}});
    SoftPlan airless = jelly.plan();
    airless.air = 0;
    SoftBody thrown(airless, {{0, 1000, 0}, {}});
    float weighs = 0;
    for (const float w : airless.weighs) {
        weighs += w;
    }
    CHECK(near(weighs, 500 * thrown.volume(), 0.001));
    thrown.push(3, {60, 0, 0}), thrown.push(40, {-20, 30, 10});
    const Vec3 before = momentum(thrown);
    const double from = middle(thrown);
    run(world, thrown, 4);  // far from where it began, so its origin has to move along
    const Vec3 after = momentum(thrown);
    const double fell = from - middle(thrown), wanted = 0.5 * static_cast<double>(kGravity) * 16 - 4 * static_cast<double>(before.y / weighs);
    std::println("a jelly falls {:.3f} m in 4 s, by the formula {:.3f}; its push aside went from {:.2f}, {:.2f} to {:.2f}, {:.2f}", fell, wanted, before.x, before.z, after.x, after.z);
    CHECK(near(fell, wanted, 0.003) && std::abs(after.x - before.x) < 0.4f && std::abs(after.z - before.z) < 0.4f && near(thrown.volume(), jelly.volume(), 0.02));
    // A level sheet falls as fast as the air lets it: where the air holds up its weight.
    SoftBody sheet(cloth({.wide = 1, .high = 1, .across = 10, .down = 10, .weighs = 0.2f, .bends = 0.01f}), {{0, 500, 0}, turn_about({1, 0, 0}, -kHalfPi)});
    run(world, sheet, 1.5f);
    const float fast = -momentum(sheet).y / 0.2f, by_formula = std::sqrt(2 * 0.2f * kGravity / (1.2f * 1.2f));
    std::println("a level sheet falls at {:.2f} m/s, by the formula {:.2f}", fast, by_formula);
    CHECK(near(fast, by_formula, 0.06));
}

void test_carries() {
    // A net of light cloth holds a crate, and all of its weight goes into the frame. No corner comes through.
    World world;
    floor(world);
    SoftPlan plan = cloth({.wide = 2.2f, .high = 2.2f, .across = 20, .down = 20, .weighs = 0.4f, .stiff = 20000, .slants = 0.3f});
    plan.parts = 32, plan.brakes = 0.1f;  // more than cloth has, so that nobody waits long
    SoftBody net(plan, {{0, 1.5, 0}, turn_about({1, 0, 0}, -kHalfPi)});
    for (std::uint32_t i = 0; i < 21 * 21; ++i) {
        if (i / 21 == 0 || i / 21 == 20 || i % 21 == 0 || i % 21 == 20) {
            net.hold(i);
            net.put(i, {(i % 21) / 10.0 - 1, 1.5, (i / 21) / 10.0 - 1});
        }
    }
    const float half = 0.25f;
    const BodyId crate = put(world, {.half = {half, half, half}}, {0.1, 2.2, 0.05}, 300, turn_about({0, 0, 1}, 0.6f) * turn_about({1, 0, 0}, 0.5f));
    float deepest = 0;
    int slept = 0;
    for (int step = 0; step < 1800 && slept == 0; ++step) {
        net.act(world, kStep), world.step(kStep);
        const Transform at = world.where(crate);
        for (std::uint32_t i = 0; i < 21 * 21; ++i) {  // points inside the crate
            const Vec3 p = turned(back(at.turn), net.at(i) - at.at);
            deepest = std::max(deepest, half - std::max({std::abs(p.x), std::abs(p.y), std::abs(p.z)}));
        }
        slept = net.asleep() && world.asleep(crate) ? step : 0;
    }
    const Place rests = world.where(crate).at;
    std::println("the net holds a crate of {:.0f} kg at a height of {:.2f} m; a point was at most {:.0f} mm in it; all sleeps after {:.1f} s", world.mass(crate), rests.y, deepest * 1000, slept / 60.0);
    // When the crate hits it, the net stops it somewhere within a step, and the world brakes it evenly over the whole of it: half a step of its way is the error.
    CHECK(rests.y > 0.6 && rests.y < 1.6 && deepest < 0.05f && slept > 0);
    // Whoever sleeps holds on: nothing moves any more.
    run(world, net, 10);
    CHECK(length(world.where(crate).at - rests) < 0.001f);
    // Pushed between the net's turn and the step, the crate has the net below it in that same step, and does not first fall as if it lay on nothing.
    net.act(world, kStep);
    world.push(crate, {1, 0, 0});
    world.step(kStep);
    std::println("pushed on the net it goes {:.4f} m/s up or down after one step; without the net it would be 0.1635", world.velocity(crate).y);
    CHECK(!world.asleep(crate) && std::abs(world.velocity(crate).y) < 0.02f);
    // Something falls in: all wakes.
    put(world, {.shape = Shape::ball, .half = {0.2f, 0, 0}}, {-0.2, 2.5, 0}, 400);
    run(world, net, 1);
    CHECK(!net.asleep() && length(world.where(crate).at - rests) > 0.001f);
    // Cut off the frame it falls, and the crate with it.
    for (std::uint32_t i = 0; i < 21 * 21; ++i) {
        net.let_go(i);
    }
    run(world, net, 4);
    CHECK(std::abs(world.where(crate).at.y - static_cast<double>(half)) < 0.05);
    for (std::uint32_t i = 0; i < 21 * 21; ++i) {
        CHECK(net.at(i).y > -0.005);
    }
}

// A crate on a net, light or heavy, with a steady force on it or none: once all of it sleeps nobody wakes, and before that the crate does not wake
// again and again while the net still moves. Another force wakes both.
void test_steady_force_on_net(float density) {
    for (const float share : {0.0f, 0.3f}) {  // of its weight, downwards
        World world;
        SoftPlan plan = cloth({.wide = 2.2f, .high = 2.2f, .across = 20, .down = 20, .weighs = 0.4f, .stiff = 20000, .slants = 0.3f});
        plan.parts = 32, plan.brakes = 0.1f;
        SoftBody net(plan, {{0, 1.5, 0}, turn_about({1, 0, 0}, -kHalfPi)});
        for (std::uint32_t i = 0; i < 21 * 21; ++i) {
            if (i / 21 == 0 || i / 21 == 20 || i % 21 == 0 || i % 21 == 20) {
                net.hold(i);
                net.put(i, {(i % 21) / 10.0 - 1, 1.5, (i / 21) / 10.0 - 1});
            }
        }
        const BodyId crate = put(world, {.half = {0.25f, 0.25f, 0.25f}}, {0.1, 1.8, 0.05}, density);
        const float weighs = world.mass(crate) * kGravity;
        int woken = 0;
        const auto act = [&](int steps, float down) {
            int awake = 0;
            for (int i = 0; i < steps; ++i) {
                const bool slept = world.asleep(crate);
                net.act(world, kStep);
                if (down > 0) {
                    world.carry(crate, {0, -down, 0}, {});
                }
                world.step(kStep);
                woken += slept && !world.asleep(crate) ? 1 : 0;
                awake += world.asleep(crate) && net.asleep() ? 0 : 1;
            }
            return awake;
        };
        const int settles = act(2400, share * weighs);
        const Place rests = world.where(crate).at;
        const int later = act(1200, share * weighs);
        std::println("a crate of {:.2f} kg on a net, pressed on by {} of its weight: it was woken {} times, {} steps until all sleeps, {} of the next 1200 awake", world.mass(crate), share, woken, settles, later);
        CHECK(world.asleep(crate) && net.asleep() && later == 0 && woken <= 2 && world.where(crate).at == rests);
        CHECK(act(10, (share + 1) * weighs) == 10);
    }
}

void test_holds_on() {
    // A strip of cloth between a hook and a crate: as long as the formula says, and the crate hangs still. Then the crate is all that is held.
    World world;
    SoftPlan plan = cloth({.wide = 0.4f, .high = 1, .across = 8, .down = 20, .weighs = 0.3f, .stiff = 4000});
    plan.air = 0, plan.parts = 32;
    SoftBody strip(plan, {{0, 5, 0}, {}});
    const BodyId crate = put(world, {.half = {0.2f, 0.1f, 0.1f}}, {0, 4.4, 0}, 5 / (8 * 0.2f * 0.1f * 0.1f));
    for (std::uint32_t i = 0; i <= 8; ++i) {
        strip.hold(i), strip.hold(180 + i, world, crate);
    }
    run(world, strip, 8);
    const double longer = 4.4 - world.where(crate).at.y, wanted = static_cast<double>(5 * kGravity) / (4000 * 0.4);
    std::println("5 kg on a strip of cloth: {:.1f} mm longer, by the formula {:.1f}", longer * 1000, wanted * 1000);
    CHECK(near(longer, wanted, 0.35) && length(world.velocity(crate)) < 0.02f);
    for (std::uint32_t i = 0; i <= 8; ++i) {
        strip.let_go(i);
    }
    const double from = world.where(crate).at.y;
    run(world, strip, 1);
    CHECK(near(from - world.where(crate).at.y, static_cast<double>(kGravity) / 2, 0.02));  // the cloth does not hold it up
    world.remove(crate);
    run(world, strip, 0.1f);  // held by nobody now
}

void test_on_ground() {
    // Over a ridge of triangles: nothing goes through, and it comes to rest.
    World world;
    Setup land;
    const std::vector<Vec3> corners{{-4, 0, -4}, {-4, 0, 4}, {0, 1, 4}, {0, 1, -4}, {4, 0, 4}, {4, 0, -4}};
    const std::vector<std::uint32_t> triangles{0, 1, 2, 0, 2, 3, 3, 2, 4, 3, 4, 5};
    land.density = 0, land.ground = std::make_shared<const Ground>(corners, triangles);
    world.add(land);
    SoftPlan plan = cloth({.wide = 2, .high = 2, .across = 20, .down = 20, .weighs = 0.3f});
    plan.friction = 1.5f;
    SoftBody blanket(plan, {{0.2, 1.4, 0}, turn_about({1, 0, 0}, -kHalfPi)});
    run(world, blanket, 8);
    double lowest = 1;
    for (std::uint32_t i = 0; i < 21 * 21; ++i) {
        const Place at = blanket.at(i);
        lowest = std::min(lowest, at.y - (1 - std::abs(at.x) / 4));
    }
    std::println("a blanket over a ridge: its lowest point {:.1f} mm over the ground, {}", lowest * 1000, blanket.asleep() ? "asleep" : "awake");
    CHECK(lowest > 0.01 && lowest < 0.03 && blanket.asleep());
}

void test_threads() {
    std::vector<Vec3> first;
    double alone = 0;
    for (const unsigned threads : {1U, 8U, 8U}) {
        Jobs jobs(threads);
        World world;
        floor(world);
        std::vector<SoftBody> all;
        for (int i = 0; i < 12; ++i) {
            const Place at{i % 4 * 1.5 - 2, 1.2 + i / 4 * 1.3, i % 3 * 0.4};
            if (i % 2 == 0) {
                all.emplace_back(soft_ball(0.4f, 5, 400, 3e4f), Transform{at, {}});
            } else {
                all.emplace_back(cloth({.wide = 1.2f, .high = 1.2f, .across = 16, .down = 16}), Transform{at, turn_about({1, 0, 0}, -1)});
            }
            put(world, {.half = {0.2f, 0.15f, 0.2f}}, at + Vec3{0.1f, 0.9f, 0}, 300);
        }
        const auto begins = std::chrono::steady_clock::now();
        for (int step = 0; step < 100; ++step) {
            act(world, all, kStep, {2, 0, 1}, &jobs);
            world.step(kStep, &jobs);
        }
        const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begins).count() / 100;
        std::vector<Vec3> now;
        for (const SoftBody& s : all) {
            now.insert(now.end(), s.points().begin(), s.points().end());
            CHECK(std::ranges::all_of(s.points(), [](Vec3 p) { return std::isfinite(p.x + p.y + p.z); }));
        }
        if (first.empty()) {
            first = now, alone = took;
        }
        CHECK(first == now);
        std::println("12 soft bodies of {} points on {} threads: {:.2f} ms a step", now.size(), threads, took);
    }
    CHECK(alone > 0);
}

void test_wrong_plans() {
    const Transform here{};
    const auto refuses = [&](const auto& spoil) {
        SoftPlan plan = soft_box({1, 1, 1}, {1, 1, 1}, 1000, 1e5f);
        spoil(plan);
        return throws<std::invalid_argument>([&] { SoftBody(plan, here); });
    };
    CHECK(!refuses([](SoftPlan&) {}));
    CHECK(refuses([](SoftPlan& p) { p.points.clear(); }) && refuses([](SoftPlan& p) { p.weighs[2] = 0; }) && refuses([](SoftPlan& p) { p.ties.push_back({0, 99, 0}); }) && refuses([](SoftPlan& p) { p.squeezes = 0.5f; }));
    CHECK(refuses([](SoftPlan& p) { std::swap(p.pieces[0][1], p.pieces[0][2]); }) && refuses([](SoftPlan& p) { p.skin.push_back(0); }) && refuses([](SoftPlan& p) { p.bends.push_back({0, 1, 2, 0}); }));
    CHECK(throws<std::invalid_argument>([] { cloth({.across = 0}); }) && throws<std::invalid_argument>([] { soft_box({1, 1, 1}, {1, 0, 1}, 1000, 1e5f); }));
    // The skin of what is solid looks outwards everywhere: reckoned from it the volume is that of all pieces.
    for (const SoftPlan& plan : {soft_box({0.5f, 0.3f, 0.2f}, {4, 3, 2}, 1000, 1e5f), soft_ball(0.7f, 5, 1000, 1e5f)}) {
        float inside = 0;
        for (std::size_t i = 0; i < plan.skin.size(); i += 3) {
            inside += dot(plan.points[plan.skin[i]], cross(plan.points[plan.skin[i + 1]], plan.points[plan.skin[i + 2]])) / 6;
        }
        CHECK(near(inside, SoftBody(plan, here).volume(), 0.001));
    }
}

// What is solved eight at a time has to come out as one after another: no two of a row share a point, and of two that share one the earlier comes first.
void test_rows_of_eight() {
    constexpr std::uint32_t kPoints = 300;
    Dice dice;
    std::vector<std::array<std::uint32_t, 3>> things(2000);
    for (auto& thing : things) {
        const std::uint32_t first = dice.next(kPoints);
        thing = {first, (first + 1 + dice.next(20)) % kPoints, (first + 30 + dice.next(200)) % kPoints};
    }
    const std::vector<Which> rows = rows_of_eight<3>(things, kPoints);
    std::vector<int> seen(things.size());
    std::vector<std::uint32_t> last(kPoints);  // who moved each point last, counted from 1
    for (const Which& row : rows) {
        for (std::size_t lane = 0; lane < kLanes; ++lane) {
            if (lane > 0 && row[lane] == row[0]) {
                continue;  // a lane that was left
            }
            ++seen[row[lane]];
            for (const std::uint32_t point : things[row[lane]]) {
                CHECK(last[point] < row[lane] + 1);
                last[point] = row[lane] + 1;
                for (std::size_t other = 0; other < lane; ++other) {
                    CHECK(row[other] == row[0] || std::ranges::find(things[row[other]], point) == things[row[other]].end());
                }
                CHECK(lane == 0 || std::ranges::find(things[row[0]], point) == things[row[0]].end());
            }
        }
    }
    CHECK(std::ranges::all_of(seen, [](int n) { return n == 1; }));
    std::println("{} things of three points in {} rows of eight", things.size(), rows.size());
    CHECK(rows.size() < things.size() / 6);
}

}  // namespace

int main(int argc, char** argv) {
    static constexpr std::array<Part, 12> kParts{{{"rows_of_eight", test_rows_of_eight}, {"stretches", test_stretches}, {"bends", test_bends}, {"falls", test_falls}, {"carries", test_carries}, {"steady_force_on_light_net", [] { test_steady_force_on_net(3.0f); }}, {"steady_force_on_heavier_net", [] { test_steady_force_on_net(30.0f); }}, {"steady_force_on_heavy_net", [] { test_steady_force_on_net(300.0f); }}, {"holds_on", test_holds_on}, {"on_ground", test_on_ground}, {"threads", test_threads}, {"wrong_plans", test_wrong_plans}}};
    run_parts(kParts, argc, argv);
    std::println("soft_body_test: all good");
}
