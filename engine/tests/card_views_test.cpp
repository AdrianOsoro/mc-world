// Several cameras in one painter, drawn in turns, against a painter for each of them: every picture has to be the same to the last byte. So whatever a
// picture leaves for the next one of the same view must not come from another view.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "engine/card/card_painter.hpp"
#include "engine/tests/card_leaks.hpp"
#include "engine/tests/check.hpp"
#include "engine/tests/parts.hpp"
#include "engine/tests/sharing_card.hpp"
#include "engine/view/eye.hpp"
#include "engine/view/lamps.hpp"
#include "engine/view/puff.hpp"
#include "engine/voxel/mesh.hpp"

using namespace engine;

namespace {

constexpr int kSkipped = 77;  // tells ctest that nothing was tested
Card* the_card = nullptr;     // for the parts of the test
constexpr int kMoving = 60, kStill = 80;  // pictures. After 64 that are all the same smoothing comes to rest, and then nothing of it is worked out any more
constexpr Place kFar{204800, 0, -102400};  // from the middle of the world, where floats would shake
constexpr ViewId kSecond{7};
constexpr std::size_t kBones = 5;
using Picture = std::vector<std::uint8_t>;

enum : CellId { nothing, stone, brick, leaves, glass, water, kinds };
const std::vector<Material> kMaterials{{}, {0.35F, 0.35F, 0.33F}, {0.45F, 0.16F, 0.1F}, {0.06F, 0.25F, 0.04F}, {0.2F, 0.3F, 0.5F, 0.4F}, {.red = 0.1F, .green = 0.2F, .blue = 0.3F, .water = 1}};

// A floor with a pond in it, a wall with a pane, and leaves.
Mesh street() {
    std::vector<Look> looks(kinds);
    for (std::size_t id = 0; id < looks.size(); ++id) {
        looks[id].material.fill(static_cast<std::uint16_t>(id));
    }
    looks[nothing].empty = true;
    looks[leaves].layer = Layer::cut_out;
    looks[glass].layer = Layer::see_through;
    looks[water].layer = Layer::water;
    const auto cells = std::make_unique<Cells>();
    for (int i = 0; i < static_cast<int>(kSectionCells); ++i) {
        const Int3 p{i % 32, i / 1024, i / 32 % 32};
        const bool pond = p.x > 18 && p.x < 27 && p.z > 17 && p.z < 25;
        CellId id = p.y == 0 ? stone : p.y == 1 ? (pond ? water : stone) : nothing;
        if (p.z == 6 && p.y > 1 && p.y < 9) {
            id = p.x > 20 && p.x < 25 && p.y > 3 && p.y < 8 ? glass : brick;
        } else if (std::hypot(p.x - 5, p.y - 5, p.z - 12) < 2.5) {
            id = leaves;
        }
        (*cells)[cell_index(p.x, p.y, p.z)] = id;
    }
    return std::make_unique<Mesher>()->build(LookTable(looks), *cells, {});
}
Mesh crate() {
    std::vector<Look> looks(kinds);
    for (std::size_t id = 0; id < looks.size(); ++id) {
        looks[id].material.fill(static_cast<std::uint16_t>(id));
    }
    looks[nothing].empty = true;
    const auto cells = std::make_unique<Cells>();
    for (const Int3 p : {Int3{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}}) {
        (*cells)[cell_index(p.x, p.y, p.z)] = brick;
    }
    return std::make_unique<Mesher>()->build(LookTable(looks), *cells, {});
}

Shape rod() {  // its corners follow one bone or two
    Shape out = capsule(0.3F, 1.2F, 24);
    for (const ShapeCorner& corner : out.corners) {
        const float high = std::clamp((corner.at.y + 1.5F) / 3, 0.0F, 0.999F) * (kBones - 1);
        const auto below = static_cast<std::uint8_t>(high);
        const auto above = static_cast<std::uint8_t>(std::lround((high - std::floor(high)) * 255));
        out.skin.push_back({.bones = {below, static_cast<std::uint8_t>(below + 1), 0, 0}, .shares = {static_cast<std::uint8_t>(255 - above), above, 0, 0}});
    }
    return out;
}
Shape flag() {
    constexpr std::uint32_t kAcross = 24, kUp = 12;
    Shape out;
    for (std::uint32_t i = 0; i < (kAcross + 1) * (kUp + 1); ++i) {
        out.corners.push_back({.at = {static_cast<float>(i % (kAcross + 1)) * 0.12F, static_cast<float>(i / (kAcross + 1)) * 0.12F, 0}, .normal = {0, 0, 1}, .along = {1, 0, 0, 1}});
    }
    for (std::uint32_t y = 0; y < kUp; ++y) {
        for (std::uint32_t x = 0; x < kAcross; ++x) {
            const std::uint32_t a = y * (kAcross + 1) + x, b = a + 1, c = a + kAcross + 1, d = c + 1;
            out.triangles.insert(out.triangles.end(), {a, b, d, a, d, c, a, d, b, a, c, d});
        }
    }
    return out;
}
std::vector<ShapeCorner> in_the_wind(const Shape& flag, float moment) {
    std::vector<ShapeCorner> out = flag.corners;
    for (ShapeCorner& corner : out) {
        corner.at.z = 0.25F * corner.at.x * std::sin(corner.at.x * 2.5F - moment * 0.4F);
    }
    return out;
}
BoxModel doll() {
    BoxModel out;
    out.palette = {{0.7F, 0.2F, 0.2F}, {0.2F, 0.3F, 0.7F}};
    out.colours = 2;
    out.parts = {{}, {}};
    out.boxes.push_back({.low = {-0.3F, 0, -0.2F}, .high = {0.3F, 1.2F, 0.2F}, .part = 0, .colour = {0, 0, 0, 0, 0, 0}});
    out.boxes.push_back({.low = {-0.2F, 1.2F, -0.2F}, .high = {0.2F, 1.6F, 0.2F}, .part = 1, .colour = {1, 1, 1, 1, 1, 1}});
    return out;
}

// A camera, and what its view wants.
struct Look_at {
    int width = 320, height = 200;
    Place from;
    Vec3 to, goes;  // from there, and how far with each picture
    double share = 1;
    float seconds = 1.0F / 60;  // between two pictures, for its eye
    std::size_t rods_from = 0;  // the ones before it are not placed: so what bends lies elsewhere than in the other view
};
const std::array<Look_at, 2> kCameras{{{.from = kFar + Vec3{14, 5, 27}, .to = {1, -2, -12}, .goes = {0.03F, 0, -0.04F}, .seconds = 0.05F},
                                       {.from = kFar + Vec3{27, 3, 11}, .to = {-12, -1, 5}, .goes = {-0.05F, 0.01F, 0.02F}, .seconds = 0.1F, .rods_from = 1}}};

Daylight dusk() {  // dark enough that lamps count
    Daylight day = afternoon();
    day.sun_light = day.sun_light * 0.25F;
    for (Vec3& light : day.sky_light) {
        light = light * 0.15F;
    }
    return day;
}

// What a game keeps in a painter, however many views there are.
struct Kept {
    explicit Kept(CardPainter& to) : painter(to), street(to.keep(::street())), crate(to.keep(::crate())), floor(to.keep_shape(rounded_box({5, 0.2F, 3}, 0.05F, 4))), ball(to.keep_shape(engine::ball(32))), rod(to.keep_shape(::rod())),
                                     waves(::flag()), flag(to.keep_shape(waves)), doll(to.keep_model(::doll())) {
        painter.use_materials(kMaterials);
        painter.use_waters(std::array{Water{}});
        painter.use_daylight(dusk());
        painter.smooth_over_time(true);
    }
    void move_on(float moment) { painter.change_shape(flag, in_the_wind(waves, moment)); }  // once for each frame

    CardPainter& painter;
    MeshHandle street, crate;
    ShapeHandle floor, ball, rod;
    Shape waves;
    ShapeHandle flag;
    ModelHandle doll;
};

// What it says of each view before its first picture.
void want(CardPainter& painter, const Look_at& look) {
    painter.draw_shadows(ShadowQuality::normal);
    painter.draw_occlusion(true);
    painter.draw_mirrors(true);
    painter.draw_glow(true);
    painter.adapt_eye(EyeRules{});
    painter.draw_share(look.share);
}

// And for each picture.
Picture picture(const Kept& kept, const Look_at& look, float moment) {
    CardPainter& painter = kept.painter;
    const Place eye = look.from + look.goes * moment;
    const Camera camera = Camera::looking(eye, eye + look.to, 65, look.width, look.height);
    const auto there = [&](Vec3 at, float turn) { return placement(Transform{kFar + at, turn_about({0, 1, 0}, turn)}, eye); };
    const auto circle = [&](float far, float fast) { return Vec3{far * std::cos(moment * fast), 0, far * std::sin(moment * fast)}; };

    const std::array<ShapeThing, 1> floor{{{.at = there({14, 2.2F, 15}, 0.3F), .surface = {.red = 0.5F, .green = 0.5F, .blue = 0.45F, .rough = 0.15F}}}};
    const std::array<ShapeThing, 2> balls{{{.at = there(Vec3{14, 3.2F, 15} + circle(1.6F, 0.07F), 0), .surface = {.red = 0.9F, .green = 0.8F, .blue = 0.5F, .rough = 0.05F, .metal = 1}},
                                           {.at = there(Vec3{17, 4.5F, 17} + circle(0.9F, -0.11F), 0), .surface = {.red = 0.2F, .green = 0.7F, .blue = 0.3F, .rough = 0.4F}}}};
    const std::array<ShapeThing, 2> rods{{{.at = there({11, 4, 13}, moment * 0.02F), .surface = {.red = 0.7F, .green = 0.3F, .blue = 0.2F}}, {.at = there({18, 4, 12}, 0), .surface = {.red = 0.3F, .green = 0.3F, .blue = 0.8F}}}};
    const std::array<ShapeThing, 1> flags{{{.at = there({12, 5, 10}, 0.2F), .surface = {.red = 0.9F, .green = 0.1F, .blue = 0.1F}}}};
    const std::array<ShapeThing, 1> panes{{{.at = there({15, 3, 19}, 0.5F), .surface = {.red = 0.5F, .green = 0.8F, .blue = 0.7F, .clear = 0.7F}}}};
    std::vector<Placement> bones;
    for (std::size_t i = 0; i < 2 * kBones; ++i) {
        const auto far = static_cast<float>(i % kBones), own = moment * 0.1F + static_cast<float>(i / kBones);
        bones.push_back(placement(Transform{{0.15 * static_cast<double>(std::sin(own + far)), 0, 0}, turn_about({0, 0, 1}, 0.25F * std::sin(own * 1.3F + far * 0.7F))}, Place{}));
    }
    constexpr std::array<std::uint64_t, 2> kBalls{11, 12}, kRods{21, 22};
    constexpr std::array<std::uint64_t, 1> kFlag{31};
    painter.place_shapes(std::array<ShapeGroup, 5>{{{.shape = kept.floor, .things = floor, .stays = 1}, {.shape = kept.ball, .things = balls, .who = kBalls}, {.shape = kept.rod, .things = std::span(rods).subspan(look.rods_from), .who = std::span(kRods).subspan(look.rods_from), .bones = std::span(bones).subspan(look.rods_from * kBones)},
                                                    {.shape = kept.flag, .things = flags, .who = kFlag}, {.shape = kept.ball, .things = panes}}});
    const std::array<Placement, 2> parts{there(Vec3{9, 2, 17} + circle(1, 0.05F), moment * 0.05F), there(Vec3{9, 2, 17} + circle(1, 0.05F), moment * 0.09F)};
    constexpr std::array<std::uint16_t, 1> kVariant{0};
    constexpr std::array<std::uint64_t, 1> kDoll{41};
    painter.place_models(std::array<ModelGroup, 1>{{{.model = kept.doll, .placements = parts, .variants = kVariant, .who = kDoll}}});
    const bool shadows = moment < kMoving;  // those of lamps are drawn anew for each picture while things are near, and then it never comes to rest
    const std::array<Lamp, 3> lamps{{{.at = kFar + Vec3{13, 6, 13}, .light = {9, 6, 3}, .reach = 14, .shadows = shadows}, {.at = kFar + (Vec3{20, 5, 16} + circle(2, 0.06F)), .light = {2, 4, 9}, .reach = 12, .shadows = shadows},
                                     {.at = kFar + Vec3{8, 4, 9}, .light = {3, 3, 3}, .reach = 6}}};
    painter.place_lamps(lamps);
    const std::array<Puff, 2> puffs{{{.at = kFar + Vec3{16, 4 + 0.01F * moment, 11}, .size = 0.8F, .colour = {0.6F, 0.6F, 0.6F}, .thick = 0.6F}, {.at = kFar + Vec3{10, 4, 19}, .size = 0.5F, .colour = {0.4F, 0.4F, 0.4F}, .thick = 0.5F}}};
    painter.place_puffs(puffs);
    painter.lay_waters(std::array{WaterSurface{.corner = kFar + Vec3{6, 2.3F, 24}, .along = {4, 0, 0}, .across = {0, 0, -3}, .water = 1}}, static_cast<double>(moment) / 20);

    const DrawItem land{kept.street, kFar}, thing{.mesh = kept.crate, .corner = kFar + (Vec3{20, 2, 12} + circle(1.5F, 0.08F)), .cell = 0.5F, .thing = 51};
    painter.throw_shadows({&land, 1}, {&land, 1});
    painter.throw_moving_shadows({&thing, 1});
    painter.let_pass(static_cast<double>(look.seconds));
    painter.draw(camera, std::array{land, thing});
    return painter.rgb();
}

// A painter for one camera alone.
struct Alone {
    Alone(Card& card, const Look_at& look) : painter(card, look.width, look.height), kept(painter) { want(painter, look); }
    CardPainter painter;
    Kept kept;
};

float moment_of(int n) { return static_cast<float>(std::min(n, kMoving)); }

struct Plan {
    std::string_view name;
    std::array<Look_at, 2> looks = kCameras;
    int second_every = 1;             // so many frames
    std::optional<int> begins_again{};  // the frame before which the second view is forgotten, and begun again
};

// Two painters that are told the same draw the same, or the comparisons below would say nothing.
void test_twins(Card& card) {
    Alone one(card, kCameras[0]), other(card, kCameras[0]);
    int differ = 0;
    for (int n = 0; n < 20; ++n) {
        one.kept.move_on(moment_of(n));
        other.kept.move_on(moment_of(n));
        differ += picture(one.kept, kCameras[0], moment_of(n)) != picture(other.kept, kCameras[0], moment_of(n)) ? 1 : 0;
    }
    std::println("{} of 20 pictures of two equal painters differ", differ);
    CHECK(differ == 0);
}

void test_in_turns(Card& card, const Plan& plan) {
    const std::array<Look_at, 2>& looks = plan.looks;
    std::array<std::unique_ptr<Alone>, 2> alone{std::make_unique<Alone>(card, looks[0]), std::make_unique<Alone>(card, looks[1])};
    CardPainter painter(card, looks[0].width, looks[0].height);
    Kept kept(painter);
    want(painter, looks[0]);
    const auto begin_second = [&] {
        painter.begin_view(kSecond, looks[1].width, looks[1].height);
        painter.use_view(kSecond);
        want(painter, looks[1]);
    };
    begin_second();
    std::array<Picture, 2> first, last;
    std::array<int, 2> differ{}, unlike{};
    for (int n = 0; n < kMoving + kStill; ++n) {
        const float moment = moment_of(n);
        if (n == plan.begins_again) {
            alone[1] = std::make_unique<Alone>(card, looks[1]);
            painter.forget_view(kSecond);
            CHECK(painter.view() == kFirstView && painter.width() == looks[0].width);
            begin_second();
        }
        if (n <= kMoving) {
            kept.move_on(moment);
            alone[0]->kept.move_on(moment);
            alone[1]->kept.move_on(moment);
        }
        for (const std::size_t i : {0U, 1U}) {
            if (i == 1 && n % plan.second_every != 0) {
                continue;
            }
            painter.use_view(i == 0 ? kFirstView : kSecond);
            const Picture together = picture(kept, looks[i], moment), expected = picture(alone[i]->kept, looks[i], moment);
            CHECK(painter.width() == looks[i].width && painter.height() == looks[i].height);
            differ[i] += together != expected ? 1 : 0;
            unlike[i] += !last[i].empty() && last[i] != together ? 1 : 0;
            first[i] = first[i].empty() ? together : first[i];
            last[i] = together;
            if (together != expected && differ[i] == 1) {
                std::println("{}: the first picture of view {} that differs is {}", plan.name, i + 1, n);
            }
        }
    }
    std::println("{}: {} and {} of {} pictures differ from those of a painter for each camera; {} and {} differ from the one before", plan.name, differ[0], differ[1], kMoving + kStill, unlike[0], unlike[1]);
    CHECK(differ[0] == 0 && differ[1] == 0);
    CHECK(unlike[0] >= kMoving - 1 && unlike[1] >= (kMoving - 1) / plan.second_every);  // or all this would prove nothing
    CHECK(unlike[0] < kMoving + kStill - 1 && (plan.second_every > 1 || unlike[1] < kMoving + kStill - 1));  // they have come to rest
}

void test_other_sizes(Card& card) {
    Plan sizes{.name = "other sizes"};
    sizes.looks[1].width = 200, sizes.looks[1].height = 260, sizes.looks[1].share = 0.7;
    test_in_turns(card, sizes);
}

// What all views share and what moves on with time: the clouds that fade in, and the six sides of the surroundings. A second view must not make that faster.
void test_shared_time(Card& card) {
    struct Yard {
        explicit Yard(Card& card) : painter(card, 320, 200), ball(painter.keep_shape(engine::ball(48))), wall(painter.keep_shape(rounded_box({8, 8, 0.3F}, 0.05F, 4))) {
            painter.smooth_over_time(true);
            painter.mirror_around(MirrorBox{.from = kFar + Vec3{0, 2, 3}, .low = kFar + Vec3{-8, -2, -2}, .high = kFar + Vec3{8, 8, 12}});
            painter.draw_clouds(true, Clouds::little_by_little);
        }
        Picture look(float red) {  // a mirror, and a wall behind the eye that changes its colour
            const Place eye = kFar + Vec3{0, 2, 6};
            const std::array<ShapeThing, 1> round{{{.at = placement(Transform{kFar + Vec3{0, 2, 1}, {}}, eye), .surface = {.red = 0.9F, .green = 0.9F, .blue = 0.9F, .rough = 0.05F, .metal = 1}}}};
            const std::array<ShapeThing, 1> behind{{{.at = placement(Transform{kFar + Vec3{0, 2, 11}, {}}, eye), .surface = {.red = red, .green = 0.3F, .blue = 0.3F}}}};
            painter.place_shapes(std::array<ShapeGroup, 2>{{{.shape = ball, .things = round}, {.shape = wall, .things = behind, .surrounds = true}}});
            painter.draw(Camera::looking(eye, eye + Vec3{0, 0.3F, -5}, 60, 320, 200), {});
            return painter.rgb();
        }
        CardPainter painter;
        ShapeHandle ball, wall;
    };
    Yard alone(card), shared(card);
    shared.painter.begin_view(kSecond, 320, 200);
    int pictures = 0, differ = 0, unlike = 0;
    Picture last;
    for (; (!alone.painter.sky_ready() || pictures < 40) && pictures < 2000; ++pictures) {
        const float red = pictures % 20 < 10 ? 0.9F : 0.1F;
        const Picture expected = alone.look(red);
        shared.painter.use_view(kFirstView);
        const Picture got = shared.look(red);
        shared.painter.use_view(kSecond);
        static_cast<void>(shared.look(red));
        differ += got != expected ? 1 : 0;
        unlike += last != expected ? 1 : 0;
        last = expected;
        CHECK(alone.painter.sky_ready() == shared.painter.sky_ready());
    }
    std::println("clouds and surroundings: {} of {} pictures differ with a second view beside them; {} differ from the one before", differ, pictures, unlike);
    CHECK(differ == 0 && pictures > 90 && pictures < 2000 && unlike > 90);
}

void test_mistakes(Card& card) {
    CardPainter painter(card, 64, 48);
    const auto refused = [](const auto& what) { return throws<std::invalid_argument>(what); };
    CHECK(refused([&] { painter.use_view(kSecond); }) && refused([&] { painter.forget_view(kSecond); }));
    CHECK(refused([&] { painter.begin_view(kFirstView, 64, 48); }) && refused([&] { painter.forget_view(kFirstView); }));
    CHECK(refused([&] { painter.begin_view(kSecond, 0, 48); }) && refused([&] { painter.use_view(kSecond); }));  // what had no size has not begun
    painter.begin_view(kSecond, 32, 24);
    CHECK(painter.view() == kFirstView && painter.width() == 64);
    CHECK(refused([&] { painter.begin_view(kSecond, 32, 24); }));
    // One setting for all, whichever view is in use, and another size for one.
    painter.use_view(kSecond);
    painter.smooth_over_time(true);
    painter.resize(40, 30);
    const Camera camera = Camera::looking({0, 0, 5}, {}, 60, 4, 3);
    for (const auto& [view, width, height] : {std::tuple{kFirstView, 64, 48}, {kSecond, 40, 30}}) {
        painter.use_view(view);
        painter.draw(camera, {});
        CHECK(painter.smooths_over_time() && painter.width() == width && painter.height() == height && painter.rgb().size() == static_cast<std::size_t>(width * height * 3));
    }
    painter.smooth_over_time(false);
    painter.draw(camera, {});
    painter.use_view(kFirstView);
    painter.draw(camera, {});
    CHECK(!painter.smooths_over_time() && painter.rgb().size() == 64U * 48 * 3);
}

}  // namespace

int main(int argc, char** argv) {
    // Mesa 26.3.3 leaves out a wait when it translates the search in mirror.glsl for AMD cards: a few hundred pixels of a mirroring ball then change from run
    // to run, with one painter and one camera as well. This makes it wait everywhere. Other drivers do not know the word.
    setenv("ACO_DEBUG", "force-waitcnt", 1);
    share_programs = true;
    std::string why;
    const std::unique_ptr<Card> card = Card::open(Desktop::none, why, true);
    if (!card) {
        std::println("skipped: {}", why);
        return kSkipped;
    }
    keep_driver_loaded();
    the_card = card.get();
    static constexpr std::array<Part, 5> kParts{{{"twins", [] { test_twins(*the_card); }},
                                                 {"in_turns", [] { test_in_turns(*the_card, {.name = "in turns"}), test_in_turns(*the_card, {.name = "the second in every third frame", .second_every = 3}); }},
                                                 {"other_sizes", [] { test_other_sizes(*the_card), test_in_turns(*the_card, {.name = "begun again", .begins_again = 25}); }},
                                                 {"shared_time", [] { test_shared_time(*the_card); }},
                                                 {"mistakes", [] { test_mistakes(*the_card); }}}};
    run_parts(kParts, argc, argv);
}
