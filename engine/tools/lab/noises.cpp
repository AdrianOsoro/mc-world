#include "engine/tools/lab/noises.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "engine/sound/made.hpp"

namespace lab {

using namespace engine;

namespace {

constexpr float kSlowest = 0.35F;         // metres a second: what comes together slower is set down, not knocked
constexpr std::size_t kMostInAStep = 12;  // when a wall falls the loudest are enough
constexpr std::array<const Rings*, static_cast<std::size_t>(Matter::count)> kRings{&kWoodRings, &kStoneRings, &kIronRings, &kSoftRings};

}  // namespace

Noises::~Noises() {
    for (const auto& kind : struck_) {
        for (const SoundHandle one : kind) {
            mixer_.forget(one);
        }
    }
    mixer_.forget(bang_);
}

SoundHandle Noises::one_of(Matter matter) {
    const auto kind = static_cast<std::size_t>(matter);
    ++next_;
    SoundHandle& one = struck_[kind][next_ % kEach];
    if (one == SoundHandle{}) {
        one = mixer_.keep(struck(*kRings[kind], next_ % kEach + 1));
    }
    return one;
}

void Noises::knocks(const rigid::World& world, const std::function<Matter(rigid::BodyId)>& is) {
    found_ = knocks_.find(world, kSlowest);
    const std::size_t many = std::min(found_.size(), kMostInAStep);
    std::ranges::partial_sort(found_, found_.begin() + static_cast<std::ptrdiff_t>(many), [](const rigid::Knock& a, const rigid::Knock& b) { return a.joules() > b.joules(); });
    for (const rigid::Knock& one : std::span(found_).first(many)) {
        const Matter a = is(one.a), b = is(one.b);
        knock(one.at, a, one.joules(), one.heavy());
        if (b != a) {  // both ring
            knock(one.at, b, one.joules() * 0.5F, one.heavy());
        }
    }
}

void Noises::knock(Place at, Matter matter, float joules, float kilos) {
    // The ear hears ten times the energy as about twice as loud. And what is larger rings lower: twice as long, half as high, eight times as heavy.
    const float loud = std::min(1.0F, 0.1F * std::pow(joules, 0.35F)), high = std::clamp(std::cbrt(25 / std::max(kilos, 0.01F)), 0.35F, 3.0F);
    if (loud > 0.01F) {
        mixer_.play(one_of(matter), {.volume = loud, .pitch = high, .at = at, .near = 4, .far = 90});
    }
}

void Noises::step_of_a_foot(Place at, float fast) { mixer_.play(one_of(next_ % 2 == 0 ? Matter::stone : Matter::soft), {.volume = 0.05F + 0.05F * fast, .pitch = 0.8F, .important = 0.5F, .at = at, .near = 3, .far = 30}); }

void Noises::bang(Place at, float size) {
    if (bang_ == SoundHandle{}) {
        bang_ = mixer_.keep(engine::bang(7));
    }
    mixer_.play(bang_, {.volume = std::min(1.5F, size), .pitch = 1 / std::cbrt(std::clamp(size, 0.2F, 5.0F)), .important = 5, .at = at, .near = 12, .far = 400});
}

CarNoise::~CarNoise() { mixer_.forget(motor_), mixer_.forget(tyres_); }

void CarNoise::add() {
    if (motor_ == SoundHandle{}) {
        static const Sound motor_turns = motor(3), tyre_squeals = squeal(5);  // made once: that takes longer than all the rest of a car
        motor_ = mixer_.keep(motor_turns), tyres_ = mixer_.keep(tyre_squeals);
    }
    cars_.push_back({.motor = mixer_.play(motor_, {.volume = 0, .loops = true, .at = Place{}, .near = 4, .far = 120}), .tyres = mixer_.play(tyres_, {.volume = 0, .loops = true, .at = Place{}, .near = 4, .far = 100})});
}

void CarNoise::go_on(std::size_t car, const rigid::World& world, const rigid::Car& is, float gas) {
    One& one = cars_[car];
    const Place at = world.where(is.body()).at;
    const Vec3 goes = world.velocity(is.body());
    one.gas += (gas - one.gas) * 0.15F;
    mixer_.move(one.motor, at, goes), mixer_.move(one.tyres, at, goes);
    mixer_.set_pitch(one.motor, is.revolutions() / 1500);  // that is how fast motor() turns
    mixer_.set_volume(one.motor, 0.14F + 0.3F * one.gas);
    float slides = 0;
    for (const rigid::Car::Wheel& wheel : is.wheels()) {
        slides += wheel.stands ? std::max(0.0F, wheel.slides - 0.7F) * wheel.load / 3000 : 0;  // a rolling tyre always slides a little, and one hears nothing
    }
    mixer_.set_volume(one.tyres, std::min(0.5F, 0.09F * slides));
    mixer_.set_pitch(one.tyres, 0.9F + std::min(0.3F, 0.03F * slides));
}

}  // namespace lab
