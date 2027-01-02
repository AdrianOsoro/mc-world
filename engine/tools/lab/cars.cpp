// Cars on a hilly round course without a block. Five drive themselves; the red one jumps over a gap and into a stack of crates, or someone gets in and
// drives it.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#include "engine/rigid/vehicles/car.hpp"
#include "engine/tools/lab/bodies.hpp"
#include "engine/tools/lab/car_looks.hpp"
#include "engine/tools/lab/noises.hpp"
#include "engine/tools/lab/scene.hpp"
#include "engine/tools/lab/triangles.hpp"
#include "engine/view/coverings.hpp"
#include "engine/view/grain.hpp"

namespace lab {

using namespace engine;
using rigid::BodyId;

namespace {

constexpr float kStep = 1.0F / 60, kPi = std::numbers::pi_v<float>;
constexpr float kWide = 72, kDeep = 104, kCell = 0.4F;  // of the land: west to east, north to south
constexpr float kRoundX = 23, kRoundZ = 38, kRoad = 3.6F;  // the course is an ellipse; half the road's width
constexpr float kFlat = 6;     // half the width of the strip down the middle, where the jump is
constexpr float kStands = 0.57F;  // a car's middle above the road
constexpr float kRampHigh = 1.1F, kTakeOff = 2, kLands = -2.5F, kRampLong = 5;  // the jump: from z = 7 up to 2, and from -2.5 down to -7.5

float smooth(float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.0F, 1.0F);
    return t * t * (3 - 2 * t);
}

Vec3 middle_of_road(float angle) {
    return {kRoundX * std::cos(angle), 0.9F + 0.8F * std::sin(2 * angle + 0.6F) + 0.4F * std::sin(3 * angle), kRoundZ * std::sin(angle)};
}
float angle_at(float x, float z) { return std::atan2(z / kRoundZ, x / kRoundX); }
float off_road(float x, float z) {  // metres from its middle, about
    const float round = std::hypot(x / kRoundX, z / kRoundZ), steep = std::hypot(x / (kRoundX * kRoundX), z / (kRoundZ * kRoundZ)) / std::max(round, 0.05F);
    return std::abs(round - 1) / std::max(steep, 0.01F);
}
float land(float x, float z) {
    const float hills = 1.6F + 1.5F * std::sin(x * 0.11F + 0.5F) * std::cos(z * 0.09F) + 0.35F * std::sin(x * 0.33F + z * 0.27F) + 4 * smooth(1.05F, 1.6F, std::hypot(x / kRoundX, z / kRoundZ));
    const float inside = hills * smooth(kFlat, kFlat + 7, std::abs(x));
    return std::lerp(middle_of_road(angle_at(x, z)).y, inside, smooth(kRoad + 0.6F, kRoad + 7, off_road(x, z)));
}

enum Kind : std::size_t { kGrass, kTar, kPaint, kConcrete, kKinds };

Triangles make_course() {
    Triangles all(kKinds);
    all.land(kWide, kDeep, kCell, land, [](float, float) { return kGrass; });
    constexpr int kPieces = 320;
    const auto across = [](int piece, float aside, float above) {
        const float angle = static_cast<float>(piece) * 2 * kPi / kPieces;
        const Vec3 along = middle_of_road(angle + 0.001F) - middle_of_road(angle - 0.001F), out = unit({along.z, 0, -along.x});
        return middle_of_road(angle) + out * aside + Vec3{0, above, 0};
    };
    const auto strip = [&](Kind kind, int piece, float in, float out, float above) {
        all.quad(kind, across(piece, in, above), across(piece + 1, in, above), across(piece + 1, out, above), across(piece, out, above));
    };
    for (int i = 0; i < kPieces; ++i) {
        constexpr float kThick = 0.05F, kLine = 0.1F, kPaintOver = 0.004F;
        strip(kTar, i, -kRoad, kRoad, kThick);
        for (const float side : {-1.0F, 1.0F}) {
            const float edge = side * kRoad, slope = side * (kRoad + 0.35F);
            const std::array low{across(i, slope, -0.1F), across(i + 1, slope, -0.1F)}, high{across(i, edge, kThick), across(i + 1, edge, kThick)};
            side > 0 ? all.quad(kTar, high[0], high[1], low[1], low[0]) : all.quad(kTar, low[0], low[1], high[1], high[0]);
            strip(kPaint, i, side * (kRoad - 0.3F) - kLine / 2, side * (kRoad - 0.3F) + kLine / 2, kThick + kPaintOver);
        }
        if (i % 5 < 2) {
            strip(kPaint, i, -kLine / 2, kLine / 2, kThick + kPaintOver);
        }
    }
    for (const float way : {1.0F, -1.0F}) {  // two ramps that look at each other over the gap
        const float edge = way > 0 ? kTakeOff : kLands, foot = edge + way * kRampLong, half = 1.7F, down = -0.3F;
        const Vec3 a{-half, down, foot}, b{half, down, foot}, c{half, kRampHigh, edge}, d{-half, kRampHigh, edge}, e{half, down, edge}, f{-half, down, edge};
        if (way > 0) {
            all.quad(kConcrete, a, b, c, d), all.quad(kConcrete, f, d, c, e);
            all.triangle(kConcrete, {b, e, c}, {Vec3{1, 0, 0}, {1, 0, 0}, {1, 0, 0}}), all.triangle(kConcrete, {a, d, f}, {Vec3{-1, 0, 0}, {-1, 0, 0}, {-1, 0, 0}});
        } else {
            all.quad(kConcrete, b, a, d, c), all.quad(kConcrete, e, c, d, f);
            all.triangle(kConcrete, {b, c, e}, {Vec3{1, 0, 0}, {1, 0, 0}, {1, 0, 0}}), all.triangle(kConcrete, {a, f, d}, {Vec3{-1, 0, 0}, {-1, 0, 0}, {-1, 0, 0}});
        }
    }
    for (int i = 0; i < 4; ++i) {  // sleepers to shake the springs
        const float z = 18 - 1.4F * static_cast<float>(i);
        all.box(kConcrete, {-1.8F, -0.2F, z - 0.12F}, {1.8F, 0.07F, z + 0.12F});
    }
    return all;
}

class Cars final : public Scene {
public:
    explicit Cars(Host& host) : jobs_(host.jobs()), painter_(host.painter()), bodies_(painter_), looks_(painter_), noises_(host), motors_(host) {
        // Always the same, and it takes most of a second: so it is made once, however often the scene begins anew.
        static const Triangles all = make_course();
        static const auto solid = all.ground();
        static const std::array grounds{make_grain({.stones = 340, .uneven = 0.55F, .gaps = 0.3F, .spots = 0.35F, .seed = 7}), make_grain({.stones = 220, .uneven = 0.3F, .gaps = 0.35F, .spots = 0.12F})};
        for (std::size_t kind = 0; kind < kKinds; ++kind) {
            shapes_[kind] = painter_.keep_shape(all.shape(kind));
        }
        textures_ = painter_.keep_textures(grounds);
        rigid::Setup ground;
        ground.ground = solid;
        world_.add(ground);
        constexpr std::array<Colour, kDriven> kColours{{{36, 84, 160}, {236, 236, 232}, {24, 26, 30}, {214, 160, 30}, {40, 110, 76}}};
        for (std::size_t i = 0; i < kDriven; ++i) {
            const float angle = 0.35F - static_cast<float>(i) * 0.62F;
            const Vec3 at = middle_of_road(angle), way = middle_of_road(angle - 0.01F) - at;  // from the east by the north to the west
            add_car(Place{} + at + Vec3{0, kStands + 0.06F, 0}, turn_about({0, 1, 0}, std::atan2(-way.x, -way.z)), kColours[i]);
        }
        add_car({0, land(0, 27) + static_cast<double>(kStands), 27}, {}, {190, 22, 20});
        for (int layer = 0; layer < 4; ++layer) {
            for (int i = 0; i < 4 - layer; ++i) {
                rigid::Setup crate{.solid = {.half = {0.4F, 0.4F, 0.4F}}, .where = {{(i - (3 - layer) / 2.0) * 0.84, 0.4 + 0.8 * layer, -20.5}, {}}, .density = 60};
                crates_.push_back({world_.add(crate), crate.where});
            }
        }
        behind_ = turned(world_.where(mine().body()).turn, {0, 0, 1});
    }
    ~Cars() override {
        painter_.place_shapes({});
        for (const ShapeHandle shape : shapes_) {
            painter_.forget_shape(shape);
        }
        painter_.forget_textures(textures_);
    }
    Cars(const Cars&) = delete;
    Cars& operator=(const Cars&) = delete;

    View view() const override { return {{9.5, 3.6, 5.5}, {-1.6, 0.2, -11}}; }

    std::optional<View> seat(double share) const override {
        const Shown& shown = shown_.back();
        const Place at = between(shown.before, world_.where(mine().body()), static_cast<float>(share)).at;
        const Vec3 behind = unit(behind_before_ + (behind_ - behind_before_) * static_cast<float>(share));
        return View{at + behind * 7.4F + Vec3{0, 2.3F, 0}, at + behind * -4 + Vec3{0, 0.5F, 0}};
    }
    void steer(const Actions& actions, bool hand_brake, bool /*down*/) override {
        const float goes = mine().speed(world_), push = actions.forward;
        const bool against = (push > 0 && goes < -0.5F) || (push < 0 && goes > 0.5F);  // backwards while it goes on: that brakes
        const float gentle = 1 / (1 + std::abs(goes) * 0.045F);  // at speed a little is much
        by_hand_ = rigid::Controls{.gas = against ? 0 : std::abs(push), .brake = against ? std::abs(push) : 0, .steer = actions.right * gentle, .backwards = push < 0 && !against, .hand_brake = hand_brake};
    }

    void step() override {
        for (Shown& s : shown_) {
            s.before = world_.where(s.car.body());
            for (std::size_t i = 0; i < s.hubs.size(); ++i) {
                s.hubs[i] = s.car.hub(s.before, i);
            }
        }
        for (Crate& crate : crates_) {
            crate.before = world_.where(crate.id);
        }
        for (std::size_t i = 0; i < kDriven; ++i) {
            const Transform& at = world_.where(shown_[i].car.body());
            const auto x = static_cast<float>(at.at.x), z = static_cast<float>(at.at.z);
            drive(shown_[i], towards(at, Place{} + middle_of_road(angle_at(x, z) - 0.2F), shown_[i].car.speed(world_), 11));
        }
        drive(shown_.back(), by_hand_ ? *by_hand_ : by_itself());
        touched_ = touched_ || by_hand_.has_value();
        by_hand_.reset();
        world_.step(kStep, &jobs_);
        for (std::size_t i = 0; i < shown_.size(); ++i) {
            motors_.go_on(i, world_, shown_[i].car, shown_[i].gas);
        }
        noises_.knocks(world_, [this](BodyId id) { return world_.mass(id) == 0 ? Matter::stone : world_.mass(id) > 500 ? Matter::iron : Matter::wood; });
        ++steps_;
        const Vec3 back = turned(world_.where(mine().body()).turn, {0, 0, 1});
        behind_before_ = behind_;
        behind_ = unit(behind_ + (Vec3{back.x, 0, back.z} - behind_) * 0.08F + Vec3{1e-4F, 0, 0});
    }

    void draw(Picture& picture, double share) override {
        const std::array<Surface, kKinds> surfaces{{{.red = 0.13F, .green = 0.21F, .blue = 0.055F}, {.red = 0.1F, .green = 0.1F, .blue = 0.105F, .rough = 0.85F}, {.red = 0.75F, .green = 0.75F, .blue = 0.72F, .rough = 0.6F}, {.red = 0.8F, .green = 0.78F, .blue = 0.73F, .rough = 0.9F}}};
        std::vector<ShapeGroup> groups;
        for (std::size_t kind = 0; kind < kKinds; ++kind) {
            land_[kind] = {placement(Transform{}, picture.camera.eye), surfaces[kind]};
            groups.push_back({.shape = shapes_[kind], .things = {&land_[kind], 1}});
            if (kind != kPaint) {
                groups.back().textures = textures_, groups.back().layer = kind == kGrass ? 0 : 1;
            }
        }
        const auto part = static_cast<float>(share);
        looks_.begin(), bodies_.begin();
        std::uint64_t who = 1;
        for (const Shown& s : shown_) {
            const Transform now = world_.where(s.car.body());
            std::array<Transform, 4> hubs;
            for (std::size_t i = 0; i < hubs.size(); ++i) {
                hubs[i] = between(s.hubs[i], s.car.hub(now, i), part);
            }
            looks_.draw(picture.camera, between(s.before, now, part), hubs, s.colour, s.brakes, who);
            who += 16;
        }
        for (const Crate& crate : crates_) {
            bodies_.draw(picture, {.half = {0.4F, 0.4F, 0.4F}}, between(crate.before, world_.where(crate.id), part), {206, 160, 98}, false, who++);
        }
        for (const ShapeGroup& group : looks_.groups()) {
            groups.push_back(group);
        }
        bodies_.end(groups);
    }

    std::uint64_t state() const override {
        std::uint64_t all = kNothingYet;
        const auto add = [&](const Transform& t) { all = mix(mix(mix(mix(all, t.at.x), t.at.y), t.at.z), t.turn.w); };
        for (const Shown& s : shown_) {
            add(world_.where(s.car.body()));
        }
        for (const Crate& crate : crates_) {
            add(world_.where(crate.id));
        }
        return all;
    }

    std::string wrong() const override {
        for (std::size_t i = 0; i < kDriven; ++i) {
            const Transform& t = world_.where(shown_[i].car.body());
            if (off_road(static_cast<float>(t.at.x), static_cast<float>(t.at.z)) > kRoad - 0.9F || turned(t.turn, {0, 1, 0}).y < 0.9F) {
                return std::format("car {} left the road at {:.1f}, {:.1f}", i + 1, t.at.x, t.at.z);
            }
        }
        if (const Transform& t = world_.where(mine().body()); steps_ == kArrived && !touched_ && (t.at.z > -12 || turned(t.turn, {0, 1, 0}).y < 0.95F)) {
            return std::format("the red car did not get over the gap: it is at {:.1f}, {:.1f}, {:.1f}", t.at.x, t.at.y, t.at.z);
        }
        return {};
    }

private:
    static constexpr std::size_t kDriven = 5;
    static constexpr int kArrived = 480;  // steps
    struct Shown {
        rigid::Car car;
        Colour colour;
        Transform before;
        std::array<Transform, 4> hubs;
        bool brakes = false;
        float gas = 0;
    };
    struct Crate {
        BodyId id;
        Transform before;
    };

    void add_car(Place at, Quat turn, Colour colour) {
        rigid::Setup body{.solid = {.half = {0.84F, 0.34F, 2.05F}}, .where = {at, turn}, .friction = 0.35F};
        body.density = 1200 / (8 * body.solid.half.x * body.solid.half.y * body.solid.half.z);
        Shown& s = shown_.emplace_back(Shown{.car = rigid::Car(world_, world_.add(body), rigid::small_car()), .colour = colour, .before = body.where, .hubs = {}});
        motors_.add();
        for (std::size_t i = 0; i < s.hubs.size(); ++i) {
            s.hubs[i] = s.car.hub(body.where, i);
        }
    }
    const rigid::Car& mine() const { return shown_.back().car; }
    void drive(Shown& s, const rigid::Controls& controls) {
        s.brakes = controls.brake > 0, s.gas = controls.gas;
        s.car.drive(world_, controls, kStep);
    }
    // Steers at a point, and keeps the speed.
    static rigid::Controls towards(const Transform& at, Place to, float goes, float wanted) {
        const Vec3 seen = turned(back(at.turn), to - at.at);
        return {.gas = std::clamp((wanted - goes) * 0.4F, 0.0F, 1.0F), .brake = std::clamp((goes - wanted - 1) * 0.3F, 0.0F, 1.0F), .steer = std::clamp(std::atan2(seen.x, -seen.z) * 1.8F, -1.0F, 1.0F)};
    }
    rigid::Controls by_itself() const {
        const Transform& at = world_.where(mine().body());
        if (at.at.z < -16 || touched_) {
            return {.brake = 1};
        }
        return towards(at, {0, 0, at.at.z - 8}, mine().speed(world_), 11);
    }

    Jobs& jobs_;
    Painter& painter_;
    Bodies bodies_;
    CarLooks looks_;
    Noises noises_;
    CarNoise motors_;
    rigid::World world_;
    TextureHandle textures_{};
    std::array<ShapeHandle, kKinds> shapes_{};
    std::array<ShapeThing, kKinds> land_;
    std::vector<Shown> shown_;  // the red one is the last
    std::vector<Crate> crates_;
    std::optional<rigid::Controls> by_hand_;  // for the next step
    bool touched_ = false;                    // someone has driven the red one
    Vec3 behind_{0, 0, 1}, behind_before_{0, 0, 1};
    int steps_ = 0;
};

const SceneEntry kEntry{"Cars", "Press C to sit in the red car: W A S D drives, Space is the hand brake, C gets out. The others drive themselves. Every wheel has a spring and a tyre that slips: look how they dive when they brake and lean in the bends.",
                        [](Host& host) { return std::make_unique<Cars>(host); }};

}  // namespace

}  // namespace lab
