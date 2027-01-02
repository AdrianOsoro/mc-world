// CardRenderer against CardPainter: the same scene told as a snapshot and told with the old calls, one group for each thing, gives the same pictures to the last
// byte. And what a snapshot promises: nothing of the game is needed once it is filled, and neither the order of adding nor another view changes a picture.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <format>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <print>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/card/card_painter.hpp"
#include "engine/card/card_renderer.hpp"
#include "engine/render/probe_light.hpp"
#include "engine/tests/card_leaks.hpp"
#include "engine/tests/check.hpp"
#include "engine/tests/dice.hpp"
#include "engine/tests/sharing_card.hpp"

using namespace engine;

namespace {

constexpr int kSkipped = 77;  // tells ctest that nothing was tested
constexpr int kPictures = 60;
constexpr double kStep = 1.0 / 64;  // seconds from one picture to the next: differences of these are exact
constexpr Place kFar{204800, 0, -102400};  // from the middle of the world, where floats would shake
constexpr std::size_t kBones = 5;
using Picture = std::vector<std::uint8_t>;

// WHAT THERE IS, by number. Meshes, materials and pictures have the same numbers in both ways of drawing.
enum MeshNumber : std::size_t { floor_mesh, wall_mesh, ball_mesh, rough_ball_mesh, rod_mesh, flag_mesh, card_mesh, meshes };
enum TextureNumber : std::size_t { planks, net, window, bumps, textures };
enum MaterialNumber : std::size_t { ground, wood, gold, lacquer, fence, leaf, pane, painted_pane, lamp, cloth, skin, wool, materials };
constexpr std::size_t kNone = std::numeric_limits<std::size_t>::max();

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
Shape sheet(std::uint32_t across, std::uint32_t up, float wide, bool both_sides) {
    Shape out;
    for (std::uint32_t i = 0; i < (across + 1) * (up + 1); ++i) {
        const float u = static_cast<float>(i % (across + 1)) / static_cast<float>(across), v = static_cast<float>(i / (across + 1)) / static_cast<float>(up);
        out.corners.push_back({.at = {u * wide, v * wide * 0.5F, 0}, .normal = {0, 0, 1}, .texture = {u * 2, 1 - v}, .along = {1, 0, 0, -1}});
    }
    for (std::uint32_t y = 0; y < up; ++y) {
        for (std::uint32_t x = 0; x < across; ++x) {
            const std::uint32_t a = y * (across + 1) + x, b = a + 1, c = a + across + 1, d = c + 1;
            out.triangles.insert(out.triangles.end(), {a, b, d, a, d, c});
            if (both_sides) {
                out.triangles.insert(out.triangles.end(), {a, d, b, a, c, d});
            }
        }
    }
    return out;
}
const Shape& mesh_of(std::size_t number) {
    static const std::array<Shape, meshes> all{rounded_box({9, 0.2F, 7}, 0.05F, 4), rounded_box({4, 2, 0.2F}, 0.05F, 4), ball(32), ball(8), rod(), sheet(24, 12, 2.5F, true), sheet(1, 1, 3, false)};
    return all.at(number);
}
std::vector<ShapeCorner> in_the_wind(int n) {
    std::vector<ShapeCorner> out = mesh_of(flag_mesh).corners;
    for (ShapeCorner& corner : out) {
        corner.at.z = 0.25F * corner.at.x * std::sin(corner.at.x * 2.5F - static_cast<float>(n) * 0.4F);
    }
    return out;
}

Image image(int width, int height, const std::function<std::array<int, 4>(int, int)>& at) {
    Image out{width, height, {}};
    for (int i = 0; i < width * height; ++i) {
        for (const int part : at(i % width, i / width)) {
            out.rgba.push_back(static_cast<std::uint8_t>(part));
        }
    }
    return out;
}
Image net_of(int each) {
    return image(64, 64, [&](int x, int y) { return std::array{200, 200, 190, x % each < each / 3 || y % each < each / 3 ? 255 : 0}; });
}
// All of other sizes: a TextureId is one picture, and nothing joins it to others.
Image image_of(std::size_t number) {
    return number == planks   ? image(128, 32, [](int x, int y) { return std::array{150 + y % 8 * 8, 100 + x % 32, 60, 255}; })
           : number == net    ? net_of(16)
                              : image(16, 48, [](int x, int y) { return std::array{255, 120 + x * 8, 90, y % 12 < 3 ? 255 : 60}; });
}
Relief relief() {
    Relief out{32, 64, {}};
    for (int i = 0; i < 32 * 64; ++i) {
        const auto slope = static_cast<std::uint8_t>(128 + (i % 8 < 4 ? 40 : -40));
        out.points.insert(out.points.end(), {slope, static_cast<std::uint8_t>(128 + i / 32 % 16), 0, 200});
    }
    return out;
}

struct Look {  // a material, its pictures by number
    Surface surface;
    std::size_t colour = kNone, relief = kNone;
};
Look material_of(std::size_t number, int n) {
    switch (number) {
        case ground: return {{.red = 0.5F, .green = 0.5F, .blue = 0.45F, .rough = 0.15F}};
        case wood: return {{.red = 0.9F, .green = 0.9F, .blue = 0.9F, .rough = 0.6F}, planks, bumps};
        case gold: return {{.red = 0.9F, .green = 0.8F, .blue = 0.5F, .rough = 0.05F, .metal = 1}};
        case lacquer: return {{.red = n < 30 ? 0.6F : 0.1F, .green = 0.05F, .blue = n < 30 ? 0.05F : 0.5F, .rough = 0.5F, .varnish = 1}};  // painted over
        case fence: return {{.red = 0.8F, .green = 0.8F, .blue = 0.8F, .rough = 0.7F, .holes = n < 40 ? 0.5F : 0.0F}, net};  // and closed
        case leaf: return {{.red = 0.2F, .green = 0.6F, .blue = 0.1F, .rough = 0.8F, .clear = 0.5F, .holes = 0.4F}, net};
        case pane: return {{.red = 0.5F, .green = 0.8F, .blue = 0.7F, .rough = 0.1F, .clear = 0.7F}};
        case painted_pane: return {{.rough = 0.1F, .clear = 0.9F}, window};
        case lamp: return {{.red = 0, .green = 0, .blue = 0, .shines = {4, 3, 1}}};
        case cloth: return {{.red = 0.9F, .green = 0.1F, .blue = 0.1F}};
        case skin: return {{.red = 0.7F, .green = 0.4F, .blue = 0.3F, .rough = 0.6F}, kNone, bumps};
        default: return {{.red = 0.3F, .green = 0.3F, .blue = 0.8F, .rough = 0.9F}};
    }
}

// THE SCENE. `mesh` and `material` of an Instance stay empty: which they are is said by number.
struct Thing {
    Instance told;
    std::size_t mesh, material;
    std::vector<Placement> bones{};
};
struct Scene {
    std::vector<Thing> things;
    std::vector<Lamp> lamps;
    std::vector<Puff> puffs;
    std::vector<WaterSurface> waters;
    std::optional<MirrorBox> box;
    double seconds = 0;
};
Scene scene_of(int n) {
    const auto moment = static_cast<float>(n);
    const auto circle = [&](float far, float fast) { return Vec3{far * std::cos(moment * fast), 0, far * std::sin(moment * fast)}; };
    const auto about = [](float turn) { return turn_about({0, 1, 0}, turn); };
    Scene out;
    const auto add = [&](const Instance& told, std::size_t mesh, std::size_t material, std::vector<Placement> bones = {}) {
        out.things.push_back({told, mesh, material, std::move(bones)});
        out.things.back().told.at = told.at + Vec3{static_cast<float>(kFar.x), 0, static_cast<float>(kFar.z)};
    };
    // What stands still: some with the number that says so, some without.
    add({.at = {0, 0, 0}, .surrounds = true, .stays = 1}, floor_mesh, ground);
    add({.at = {-1, 2, -5}, .surrounds = true, .stays = 2}, wall_mesh, wood);
    add({.at = {-7, 2, 0}, .turn = about(1.57F), .surrounds = true}, wall_mesh, wood);
    // Its net is another one from picture 20 on, and has no holes from picture 40 on; the shadow has to go along. The old calls want to be told so.
    add({.at = {2, 0.2, 3}, .turn = about(0.4F), .stays = 3}, card_mesh, fence);
    add({.at = {-4, 0.3, 2}, .turn = about(-0.5F), .stays = 1}, card_mesh, leaf);
    add({.at = {5, 1.2, -2}, .size = {0.5F, 1, 1.5F}, .stays = n < 15 ? 7U : 8U}, ball_mesh, wool);
    add({.at = {n < 15 ? 3.0 : 4.0, 1, -3.5}, .size = {0.6F, 0.6F, 0.6F}, .stays = n < 15 ? 7U : 8U}, ball_mesh, wool);
    add({.at = {6, 1, 2}}, ball_mesh, kNone);  // without a material
    add({.at = {3.2, 2.4, -1}, .size = {0.2F, 0.2F, 0.2F}}, ball_mesh, lamp);
    // What moves.
    add({.at = Place{0, 1.3, 0} + circle(2, 0.07F), .id = InstanceId{11}}, ball_mesh, gold);
    add({.at = Place{1, 2.6, 1} + circle(1.2F, -0.11F), .size = {0.5F, 0.7F, 0.5F}, .id = InstanceId{12}}, ball_mesh, lacquer);
    for (const std::uint32_t part : {0U, 1U}) {  // two of one thing
        add({.at = Place{-3, 1 + 1.2 * part, 3} + circle(0.8F, 0.06F), .turn = about(moment * 0.05F), .size = {0.5F, 0.5F, 0.9F}, .id = InstanceId{13}, .part = part}, ball_mesh, wood);
    }
    add({.at = Place{1, 0.4, 4.5} + circle(0.5F, 0.09F), .turn = about(moment * 0.03F), .id = InstanceId{14}}, card_mesh, leaf);
    add({.at = {-2, 1, -2}, .turn = about(0.2F), .id = InstanceId{15}}, flag_mesh, cloth);
    // A fine one without a shadow, and a simple one in its place for the shadow alone.
    const Place twice = Place{4, 1.1, 1} + circle(0.6F, -0.08F);
    add({.at = twice, .id = InstanceId{16}, .no_shadow = true}, ball_mesh, gold);
    add({.at = twice, .id = InstanceId{16}, .part = 1, .only_shadow = true}, rough_ball_mesh, wool);
    // And each alone, where one sees what is missing or too much.
    add({.at = Place{-1.5, 3, 1} + circle(0.5F, 0.05F), .size = {0.4F, 0.4F, 0.4F}, .id = InstanceId{17}, .only_shadow = true}, rough_ball_mesh, wool);
    add({.at = Place{-2.5, 0.8, 5} + circle(0.3F, 0.05F), .size = {0.4F, 0.4F, 0.4F}, .id = InstanceId{18}, .no_shadow = true}, ball_mesh, wool);
    // What bends: the same mesh with more bones than it follows, without a number, and straight.
    const auto bones = [&](std::size_t count, float own) {
        std::vector<Placement> all;
        for (std::size_t i = 0; i < count; ++i) {
            const auto far = static_cast<float>(i);
            all.push_back(placement(Transform{{0.15 * static_cast<double>(std::sin(own + far)), 0, 0}, turn_about({0, 0, 1}, 0.25F * std::sin(own * 1.3F + far * 0.7F))}, Place{}));
        }
        return all;
    };
    add({.at = {-4, 1.9, -2}, .turn = about(moment * 0.02F), .id = InstanceId{21}}, rod_mesh, skin, bones(kBones, moment * 0.1F));
    add({.at = {2.5, 1.9, -3}, .id = InstanceId{22}}, rod_mesh, skin, bones(kBones, moment * 0.13F + 1));
    add({.at = {-5.5, 1.9, 1}, .id = InstanceId{23}}, rod_mesh, skin, bones(kBones + 2, moment * 0.09F + 2));
    add({.at = {6.5, 1.9, -4}}, rod_mesh, skin, bones(kBones, 3));
    add({.at = {7.5, 1.9, -2}, .id = InstanceId{24}}, rod_mesh, skin);
    // What one sees through, one behind the other.
    add({.at = {0, 1.2, 3.5}, .size = {0.7F, 0.7F, 0.7F}}, ball_mesh, pane);
    add({.at = Place{0.5, 1.4, 2} + circle(0.5F, 0.1F), .size = {0.5F, 0.5F, 0.5F}, .id = InstanceId{31}}, ball_mesh, pane);
    add({.at = {-1, 0.3, 4.2}, .turn = about(0.1F)}, card_mesh, painted_pane);

    const auto there = [](Vec3 at) { return kFar + at; };
    // In the order of their places, which is how a CardRenderer takes them: light is a sum of floats, and another order is another last digit.
    out.lamps = {{.at = there({-5, 3, 1}), .light = {3, 3, 3}, .reach = 6}, {.at = there({-1, 4, 2}), .light = {9, 6, 3}, .reach = 14, .shadows = true}, {.at = there(Vec3{4, 3, 0} + circle(0.9F, 0.06F)), .light = {2, 4, 9}, .reach = 12, .shadows = true}};
    out.puffs = {{.at = there({-3, 2, 1}), .size = 0.5F, .colour = {0.4F, 0.4F, 0.4F}, .thick = 0.5F}, {.at = there({1, 2 + 0.01F * moment, -1}), .size = 0.8F, .colour = {0.6F, 0.6F, 0.6F}, .thick = 0.6F, .changed = moment * 0.01F},
                 {.at = there({3, 1, 2}), .size = 0.3F, .kelvin = 1600}};
    out.waters = {{.corner = there({-8, 0.3F, 7}), .along = {6, 0, 0}, .across = {0, 0, -3}, .water = 1}, {.corner = there({3, 0.35F, 7}), .along = {4, 0, 0}, .across = {0, 0, -2.5F}, .water = 2}};
    if (n < 50) {
        out.box = MirrorBox{.from = there({0, 2, 0}), .low = there({-8, 0, -6}), .high = there({8, 6, 8})};
    }
    out.seconds = 1e5 + n * kStep;
    return out;
}
Daylight day_of(int n) {  // dark enough that lamps count; and the sun goes on once
    Daylight day = n < 25 ? afternoon() : daylight_at(unit({0.4F, 0.35F, 0.6F}));
    day.sun_light = day.sun_light * 0.25F;
    for (Vec3& light : day.sky_light) {
        light = light * 0.15F;
    }
    return day;
}
bool day_begins(int n) { return n == 0 || n == 25; }
std::vector<Probe> glow_of_walls() {
    std::vector<Probe> out(4UZ * 3 * 4);
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i].counts = 1;
        out[i].light.fill({0.05F + 0.01F * static_cast<float>(i % 4), 0.04F, 0.02F + 0.01F * static_cast<float>(i / 12)});
    }
    return out;
}
bool has_probes(int n) { return n >= 10 && n < 45; }
ProbeBox probe_box() { return {.low = kFar + Vec3{-8, 0, -6}, .counts = {4, 3, 4}, .apart = 5}; }
const std::array<Water, 2> kWaters{Water{}, Water{.red = 0.05F, .green = 0.03F, .blue = 0.01F, .sees = 1, .rough = 0.05F}};

// WHO LOOKS.
struct Eye {
    ViewId id;
    int width = 320, height = 200;
    Vec3 from, to, goes;  // from there, and how far with each picture
    CardLook look{.shadows = ShadowQuality::normal, .occlusion = true, .mirrors = true, .glow = true};
};
const Eye kFront{.id = ViewId{3}, .from = {1, 3.5F, 11}, .to = {-0.1F, -0.3F, -1}, .goes = {0.03F, 0, -0.04F}};
const Eye kSide{.id = ViewId{9}, .width = 200, .height = 260, .from = {10, 2.5F, 4}, .to = {-1, -0.15F, -0.3F}, .goes = {-0.05F, 0.01F, 0.02F}, .look = {.shadows = ShadowQuality::normal, .occlusion = true, .mirrors = true, .glow = true, .share = 0.7}};
Camera camera_of(const Eye& eye, int n) {
    const Place from = kFar + eye.from + eye.goes * static_cast<float>(n);
    return Camera::looking(from, from + eye.to, 65, eye.width, eye.height);
}

// THE OLD WAY: one group for each thing, in the order in which the scene names them.
class Old {
public:
    Old(Card& card, const Eye& eye) : painter_(card, eye.width, eye.height), eye_(eye) {
        painter_.smooth_over_time(true);
        painter_.draw_shadows(eye.look.shadows);
        painter_.draw_occlusion(eye.look.occlusion);
        painter_.draw_mirrors(eye.look.mirrors);
        painter_.draw_glow(eye.look.glow);
        painter_.draw_share(eye.look.share);
        painter_.adapt_eye(EyeRules{});
        painter_.use_waters(kWaters);
        for (std::size_t i = 0; i < meshes; ++i) {
            mesh_[i] = painter_.keep_shape(mesh_of(i));
        }
        for (const std::size_t i : {planks, net, window}) {
            texture_[i] = painter_.keep_textures(std::array{image_of(i)});
        }
        texture_[bumps] = painter_.keep_reliefs(std::array{relief()});
    }
    Picture draw(int n) {
        if (day_begins(n)) {
            painter_.use_daylight(day_of(n));
        }
        if (has_probes(n) != has_probes(n - 1)) {
            const std::vector<Probe> probes = has_probes(n) ? glow_of_walls() : std::vector<Probe>{};
            painter_.throw_light({probe_box(), probes});
        }
        if (n == 20) {
            painter_.forget_textures(std::exchange(texture_[net], painter_.keep_textures(std::array{net_of(32)})));
        }
        painter_.change_shape(mesh_[flag_mesh], in_the_wind(n));
        const Scene scene = scene_of(n);
        if (n == 0 || n == 50) {
            painter_.mirror_around(scene.box);
        }
        const Camera camera = camera_of(eye_, n);
        std::vector<ShapeThing> things;
        std::vector<std::uint64_t> who;
        for (const Thing& thing : scene.things) {
            things.push_back({sized(placement({thing.told.at, thing.told.turn}, camera.eye), thing.told.size), thing.material == kNone ? Surface{} : material_of(thing.material, n).surface});
            who.push_back(static_cast<std::uint64_t>(thing.told.id) * 2 + thing.told.part);
        }
        std::vector<ShapeGroup> groups;
        for (std::size_t i = 0; i < things.size(); ++i) {
            const Thing& thing = scene.things[i];
            const Look look = thing.material == kNone ? Look{} : material_of(thing.material, n);
            groups.push_back({.shape = mesh_[thing.mesh], .things = std::span(things).subspan(i, 1), .only_shadow = thing.told.only_shadow, .textures = look.colour == kNone ? TextureHandle{} : texture_[look.colour],
                              .who = thing.told.id == InstanceId{} ? std::span<const std::uint64_t>{} : std::span(who).subspan(i, 1), .reliefs = look.relief == kNone ? TextureHandle{} : texture_[look.relief], .bones = thing.bones,
                              .no_shadow = thing.told.no_shadow, .surrounds = thing.told.surrounds, .stays = thing.material != fence ? thing.told.stays : n < 20 ? 3U : n < 40 ? 4U : 5U});
        }
        painter_.place_shapes(groups);
        painter_.place_lamps(scene.lamps);
        painter_.place_puffs(scene.puffs);
        painter_.lay_waters(scene.waters, scene.seconds);
        painter_.let_pass(n == 0 ? 0 : kStep);
        painter_.draw(camera, {});
        return painter_.rgb();
    }
    const CardNumbers& numbers() const { return painter_.numbers(); }

private:
    CardPainter painter_;
    Eye eye_;
    std::array<ShapeHandle, meshes> mesh_{};
    std::array<TextureHandle, textures> texture_{};
};

// THE NEW WAY.
struct Habits {  // of the game that fills the snapshot
    bool tidy_early = false;               // all that it filled the snapshot from is spoilt and gone before the picture is drawn, and the snapshot right after
    std::optional<std::uint32_t> shuffled{};  // adds its things, lamps, puffs and waters in an order that these dice say, another one for each picture
    std::optional<int> exchanged{};        // from this picture on what moves has other meshes of the same form
    bool under_other_numbers = false;      // and is another thing as well
    bool no_box = false;                   // does not ask for the surroundings
};
// The same to look at, but nothing in it lies where it did: three corners of a triangle that has no area come first, and two more of them last.
Shape another_of_its_form(const Shape& from) {
    Shape out = from;
    const ShapeCorner& one = from.corners.front();
    out.corners.insert(out.corners.begin(), 3, one);
    out.corners.insert(out.corners.end(), 2, one);
    for (std::uint32_t& corner : out.triangles) {
        corner += 3;
    }
    if (!from.skin.empty()) {
        out.skin.insert(out.skin.begin(), 3, from.skin.front());
        out.skin.insert(out.skin.end(), 2, from.skin.front());
    }
    return out;
}
class New {
public:
    New(Card& card, std::vector<Eye> eyes, Habits habits = {}) : renderer_(card), eyes_(std::move(eyes)), habits_(habits), dice_{habits.shuffled.value_or(1)} {
        renderer_.smooth_over_time(true);
        for (const Eye& eye : eyes_) {
            renderer_.look(eye.id, eye.look);
        }
        renderer_.use_waters(kWaters);
        for (std::size_t i = 0; i < meshes; ++i) {
            mesh_[i] = renderer_.keep(mesh_of(i));
            other_mesh_[i] = renderer_.keep(another_of_its_form(mesh_of(i)));
        }
        for (const std::size_t i : {planks, net, window}) {
            texture_[i] = renderer_.keep(image_of(i));
        }
        texture_[bumps] = renderer_.keep(relief());
        for (std::size_t i = 0; i < materials; ++i) {
            material_[i] = renderer_.keep(material(i, 0));
        }
    }
    void draw(int n) {
        if (n == 20) {
            renderer_.change(texture_[net], net_of(32));
        }
        for (std::size_t i = 0; i < materials; ++i) {
            renderer_.change(material_[i], material(i, n));
        }
        renderer_.change(mesh_[flag_mesh], in_the_wind(n));

        auto scene = std::make_unique<Scene>(scene_of(n));
        if (habits_.shuffled) {
            shuffle(scene->things), shuffle(scene->lamps), shuffle(scene->puffs), shuffle(scene->waters);
        }
        snapshot_.clear();
        for (Thing& thing : scene->things) {
            Instance told = thing.told;
            const bool exchanged = habits_.exchanged && n >= *habits_.exchanged && told.id != InstanceId{} && thing.mesh != flag_mesh;
            told.mesh = (exchanged ? other_mesh_ : mesh_)[thing.mesh];
            told.material = thing.material == kNone ? MaterialId{} : material_[thing.material];
            told.bones = thing.bones;
            told.id = exchanged && habits_.under_other_numbers ? InstanceId{static_cast<std::uint64_t>(told.id) + 1000} : told.id;
            CHECK(snapshot_.add(told));
            if (habits_.tidy_early) {
                std::ranges::fill(thing.bones, Placement{{9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9}});
            }
        }
        const auto add_all = [&](auto& all) {
            for (auto& one : all) {
                CHECK(snapshot_.add(one));
                one = {};
            }
        };
        add_all(scene->lamps), add_all(scene->puffs), add_all(scene->waters);
        if (scene->box && !habits_.no_box) {
            CHECK(snapshot_.mirror_around(*scene->box));
        }
        snapshot_.seconds = scene->seconds;
        if (habits_.tidy_early && day_begins(n)) {
            day_.reset();  // so the next may get the same address, if nobody else has kept this one
        }
        if (day_begins(n)) {
            day_ = std::make_shared<Daylight>(day_of(n));
        }
        if (has_probes(n) != has_probes(n - 1)) {
            probes_ = has_probes(n) ? std::make_shared<ProbeLight>(LightProbes{probe_box(), glow_of_walls()}) : nullptr;
        }
        snapshot_.day = day_, snapshot_.probes = probes_;
        if (habits_.tidy_early) {
            scene.reset();
            day_.reset(), probes_.reset();
        }
        std::vector<View> views;
        for (const Eye& eye : eyes_) {
            views.push_back({.id = eye.id, .camera = camera_of(eye, n), .width = eye.width, .height = eye.height, .exposure = EyeRules{}});
        }
        renderer_.draw(snapshot_, views);
        if (habits_.tidy_early) {  // the card may still be drawing. Whoever gets this memory next writes something else there
            day_ = snapshot_.day, probes_ = snapshot_.probes;
            snapshot_.clear();
            for (int i = 0; i < 100; ++i) {
                const std::array<Placement, kBones> rubbish{};
                snapshot_.add({.at = {1, 2, 3}, .mesh = mesh_[wall_mesh], .material = material_[pane], .bones = rubbish});
                snapshot_.add(Lamp{.at = {}, .light = {99, 99, 99}});
                snapshot_.add(Puff{});
            }
        }
    }
    Picture picture(ViewId view) const { return renderer_.rgb(view); }
    const CardNumbers& numbers(ViewId view) const { return renderer_.numbers(view); }

private:
    SurfaceMaterial material(std::size_t number, int n) const {
        const Look look = material_of(number, n);
        return {look.surface, look.colour == kNone ? TextureId{} : texture_[look.colour], look.relief == kNone ? TextureId{} : texture_[look.relief]};
    }
    template <typename T>
    void shuffle(std::vector<T>& all) {
        for (std::size_t i = all.size(); i > 1; --i) {
            std::swap(all[i - 1], all[dice_.next(static_cast<std::uint32_t>(i))]);
        }
    }

    CardRenderer renderer_;
    std::vector<Eye> eyes_;
    Habits habits_;
    Dice dice_;
    Snapshot snapshot_;
    std::array<MeshId, meshes> mesh_{}, other_mesh_{};
    std::array<TextureId, textures> texture_{};
    std::array<MaterialId, materials> material_{};
    std::shared_ptr<const Daylight> day_;
    std::shared_ptr<const ProbeLight> probes_;
};

// How many pictures differ, and where that begins.
struct Differences {
    int count = 0;
    std::optional<int> first{};
    void take(int n, bool differs) {
        count += differs ? 1 : 0;
        first = differs && !first ? n : first;
    }
};
void tell(std::string_view what, const Differences& found) {
    std::println("{}: {} of {} pictures differ{}", what, found.count, kPictures, found.first ? std::format(", the first is {}", *found.first) : "");
}

// What the old calls draw, for all that follows. Two painters first, or the rest would say nothing.
std::vector<Picture> test_old_twins(Card& card) {
    Old one(card, kFront), other(card, kFront);
    std::vector<Picture> out;
    Differences found, unlike;
    for (int n = 0; n < kPictures; ++n) {
        out.push_back(one.draw(n));
        found.take(n, out.back() != other.draw(n));
        unlike.take(n, n > 0 && out[out.size() - 2] != out.back());
    }
    tell("two painters that are told the same", found);
    CHECK(found.count == 0 && unlike.count == kPictures - 1);
    return out;
}

void test_as_before(Card& card, const std::vector<Picture>& before, std::string_view name, const Habits& habits) {
    New now(card, {kFront}, habits);
    Differences found;
    for (int n = 0; n < kPictures; ++n) {
        now.draw(n);
        found.take(n, now.picture(kFront.id) != before[static_cast<std::size_t>(n)]);
    }
    tell(name, found);
    CHECK(found.count == 0);
}

// What stands still keeps its shadows, and things that share mesh and pictures share a call.
void test_little_work(Card& card) {
    Old old(card, kFront);
    New now(card, {kFront});
    std::size_t old_maps = 0, maps = 0, old_calls = 0, calls = 0;
    for (int n = 0; n < 12; ++n) {
        static_cast<void>(old.draw(n));
        now.draw(n);
        old_maps += old.numbers().shadow_maps, maps += now.numbers(kFront.id).shadow_maps;
        old_calls += old.numbers().calls, calls += now.numbers(kFront.id).calls;
    }
    std::println("12 pictures: {} shadow maps of the still and {} calls with the old calls, {} and {} with snapshots", old_maps, old_calls, maps, calls);
    CHECK(maps == old_maps && calls < old_calls);
}

// An exchange that nobody can see is one whose motion goes on. That the eye can tell is shown by the same exchange with other numbers.
void test_exchange(Card& card, const std::vector<Picture>& before) {
    constexpr int kAt = 12;
    New same(card, {kFront}, {.exchanged = kAt}), others(card, {kFront}, {.exchanged = kAt, .under_other_numbers = true});
    Differences found, unlike;
    for (int n = 0; n < kPictures; ++n) {
        same.draw(n), others.draw(n);
        found.take(n, same.picture(kFront.id) != before[static_cast<std::size_t>(n)]);
        unlike.take(n, others.picture(kFront.id) != before[static_cast<std::size_t>(n)]);
    }
    tell("other meshes under the same numbers", found);
    tell("other meshes under other numbers", unlike);
    CHECK(found.count == 0);
    CHECK(unlike.first == kAt);
}

// The surroundings are taken once for all views, with the light and for the eye of the first: so there is no box here.
void test_two_views(Card& card) {
    const Habits no_box{.no_box = true};
    New both(card, {kFront, kSide}, no_box), front(card, {kFront}, no_box), side(card, {kSide}, no_box);
    Differences first, second;
    for (int n = 0; n < kPictures; ++n) {
        both.draw(n), front.draw(n), side.draw(n);
        first.take(n, both.picture(kFront.id) != front.picture(kFront.id));
        second.take(n, both.picture(kSide.id) != side.picture(kSide.id));
    }
    tell("two views in one renderer, the first", first);
    tell("the second", second);
    CHECK(first.count == 0 && second.count == 0);
}

// While things only move, a renderer goes on with the order that it found before. One that has to sort them anew for each picture, because there is a thing
// without an id far behind the eye, draws the same, whatever changes in between.
void test_kept_order(Card& card) {
    struct Game {
        explicit Game(Card& card) : renderer(card) {
            renderer.smooth_over_time(true);
            renderer.look(ViewId{}, {.shadows = ShadowQuality::normal});
            for (const int parts : {8, 12, 20}) {
                mesh.push_back(renderer.keep(ball(parts)));
            }
            picture = {renderer.keep(net_of(16)), renderer.keep(net_of(32))};
            for (int i = 0; i < 4; ++i) {
                material.push_back(renderer.keep(SurfaceMaterial{.surface = {.red = 0.2F * static_cast<float>(i)}, .colour = picture[i % 2]}));
            }
        }
        CardRenderer renderer;
        std::vector<MeshId> mesh;
        std::vector<TextureId> picture;
        std::vector<MaterialId> material;
    };
    struct One {
        std::uint32_t mesh, material;
        InstanceId id;
        bool no_shadow = false;
        std::uint64_t stays = 0;
    };
    Game keeps(card), sorts(card);
    Dice dice;
    std::vector<One> things;
    for (std::uint32_t i = 0; i < 24; ++i) {
        things.push_back({dice.next(3), dice.next(4), InstanceId{i + 1}});
    }
    Differences found;
    for (int n = 0; n < kPictures; ++n) {
        One& one = things[dice.next(24)];
        const std::uint32_t what = n % 2 == 0 ? 99 : static_cast<std::uint32_t>(n / 2) % 9;  // every other picture is as the one before
        const std::uint32_t which = dice.next(4);
        switch (what) {
            case 0: one.mesh = (one.mesh + 1) % 3; break;
            case 1: one.material = (one.material + 1) % 4; break;
            case 2: one.no_shadow = !one.no_shadow; break;
            case 3: one.stays = one.stays + 1; break;
            case 4: std::swap(one, things[dice.next(24)]); break;
            case 5: one.id = InstanceId{static_cast<std::uint64_t>(n) + 1000}; break;
            default: break;
        }
        std::array<Picture, 2> seen;
        for (std::size_t i = 0; i < 2; ++i) {
            Game& game = i == 0 ? keeps : sorts;
            const std::array<Surface, 3> other{Surface{.green = 0.3F, .clear = 0.6F}, Surface{.holes = 0.5F}, Surface{.rough = 0.1F}};
            if (what == 6) {
                game.renderer.change(game.material[which], {.surface = other.at(static_cast<std::size_t>(n) % 3), .colour = game.picture[0]});
            } else if (what == 7) {  // only its picture
                game.renderer.change(game.material[2], {.surface = {.red = 0.4F}, .colour = game.picture[static_cast<std::size_t>(n / 18) % 2]});
            } else if (what == 8 && n > 30) {
                game.renderer.forget(game.material[which]);
                game.material[which] = game.renderer.keep(SurfaceMaterial{.surface = {.blue = 0.1F}});
            }
            Snapshot snapshot;
            for (std::size_t k = 0; k < things.size(); ++k) {
                const One& thing = things[k];
                const double along = static_cast<double>(static_cast<std::uint64_t>(thing.id) % 24);
                snapshot.add({.at = {along * 0.4 - 4.5 + (thing.stays > 0 ? 0 : n * 0.01), std::fmod(along * 0.7, 3.0), 0}, .size = {0.4F, 0.4F, 0.4F}, .mesh = game.mesh[thing.mesh], .material = game.material[thing.material], .id = thing.id,
                              .no_shadow = thing.no_shadow, .stays = thing.stays});
            }
            if (i == 1) {
                snapshot.add({.at = {0, 0, 900}, .mesh = game.mesh[0]});
            }
            game.renderer.draw(snapshot, std::array{View{.camera = Camera::looking({0, 3, 7}, {0, 1, 0}, 60, 160, 100), .width = 160, .height = 100}});
            seen[i] = game.renderer.rgb(ViewId{});
        }
        found.take(n, seen[0] != seen[1]);
    }
    tell("an order that is kept", found);
    CHECK(found.count == 0);
}

struct Unknown {  // what some module adds to a snapshot
    bool there = true;
    void clear() { there = false; }
    bool empty() const { return !there; }
};

void test_unknown_part(Card& card) {
    CardRenderer renderer(card);
    const std::array<View, 1> views{View{.camera = Camera::looking({0, 2, 0}, {5, 1, 5}, 70, 64, 40), .width = 64, .height = 40}};
    Snapshot snapshot;
    renderer.draw(snapshot, views);
    snapshot.part<Unknown>();
    CHECK(throws<std::invalid_argument>([&] { renderer.draw(snapshot, views); }) && throws<std::invalid_argument>([&] { renderer.draw(snapshot, {}); }));
    snapshot.clear();
    renderer.draw(snapshot, views);
}

void test_mistakes(Card& card) {
    CardRenderer renderer(card);
    const auto refused = [](const auto& what) { return throws<std::invalid_argument>(what); };
    const ViewId view{5};
    const MeshId round = renderer.keep(ball(16)), bent = renderer.keep(rod());
    const MaterialId red = renderer.keep(SurfaceMaterial{.surface = {.red = 0.9F, .green = 0.1F, .blue = 0.1F}});
    const Camera camera = Camera::looking({0, 0, 5}, {}, 60, 4, 3);
    const auto picture = [&](MeshId mesh, MaterialId material, double seconds = 0, int width = 64) {
        Snapshot snapshot;
        snapshot.add({.at = {}, .mesh = mesh, .material = material});
        snapshot.seconds = seconds;
        renderer.draw(snapshot, std::array{View{.id = view, .camera = camera, .width = width, .height = 48}});
        return renderer.rgb(view);
    };
    CHECK(refused([&] { static_cast<void>(renderer.rgb(view)); }) && refused([&] { static_cast<void>(renderer.numbers(view)); }));
    CHECK(refused([&] { renderer.look(view, {.share = 0.2}); }));
    const Picture empty = picture(MeshId{}, red), seen = picture(round, red);
    CHECK(empty != seen && seen.size() == 64U * 48 * 3);
    CHECK(picture(round, red, 1, 80).size() == 80U * 48 * 3);

    // What does not fit, or is no longer there, changes nothing.
    std::vector<ShapeCorner> corners = ball(16).corners;
    corners[3].at.x = std::numeric_limits<float>::quiet_NaN();
    CHECK(refused([&] { renderer.change(round, corners); }) && refused([&] { renderer.change(round, std::span(corners).first(3)); }));
    CHECK(refused([&] { renderer.change(bent, rod().corners); }));
    CHECK(refused([&] { renderer.change(red, {.surface = {.metal = 2}}); }) && refused([&] { static_cast<void>(renderer.keep(SurfaceMaterial{.surface = {.rough = -1}})); }));
    const TextureId colours = renderer.keep(image_of(planks));
    renderer.change(colours, relief());  // it is no relief
    CHECK(refused([&] { renderer.change(colours, Image{}); }));
    const NumberImage one_point{.width = 1, .height = 1, .rgba = {1, 2, 3, 4}};
    renderer.change(colours, one_point);  // nor numbers
    const TextureId numbers = renderer.keep(one_point);
    renderer.change(numbers, NumberImage{.width = 1, .height = 1, .rgba = {1, 2, 3, 4}, .kind = NumberImage::Kind::normals});
    CHECK(refused([&] { static_cast<void>(renderer.keep(NumberImage{.width = 2, .height = 1, .rgba = {1}})); }));
    const auto refused_with = [&](auto&& spoil) {
        SurfaceMaterial wrong;
        spoil(wrong.maps.emplace());
        return refused([&] { static_cast<void>(renderer.keep(wrong)); });
    };
    CHECK(!refused_with([](auto&) {}));
    CHECK(refused_with([](auto& m) { m.rough = 2; }) && refused_with([](auto& m) { m.normal_scale = std::numeric_limits<float>::infinity(); }) && refused_with([](auto& m) { m.ior = 0.5F; }));
    CHECK(refused_with([](auto& m) { m.specular = -1; }) && refused_with([](auto& m) { m.glow.set = 2; }) && refused_with([](auto& m) { m.glows[1] = -1; }));
    CHECK(refused_with([](auto& m) { m.colour.moved[5] = std::numeric_limits<float>::quiet_NaN(); }));
    Shape lacks = ball(16);
    lacks.extra.resize(3);
    CHECK(refused([&] { static_cast<void>(renderer.keep(lacks)); }));
    renderer.change(red, {.surface = {.red = 0.9F, .green = 0.1F, .blue = 0.1F}, .relief = colours});  // and is not taken for one
    CHECK(picture(round, red) == seen);
    CHECK(picture(round, red, std::numeric_limits<double>::infinity()) == seen);

    renderer.forget(red);
    const Picture white = picture(round, red);
    CHECK(white != seen && white == picture(round, MaterialId{}));
    renderer.forget(round);
    CHECK(picture(round, red) == empty);
    renderer.forget_view(view);
    CHECK(refused([&] { static_cast<void>(renderer.rgb(view)); }));
    renderer.forget_view(view);

    // A view that cannot be drawn, and one that comes twice, are left out.
    const Snapshot nothing;
    const View good{.id = view, .camera = camera, .width = 64, .height = 48};
    renderer.draw(nothing, std::array{View{.id = ViewId{6}, .camera = camera, .width = 0, .height = 48}, good, good});
    CHECK(renderer.rgb(view).size() == 64U * 48 * 3 && refused([&] { static_cast<void>(renderer.rgb(ViewId{6})); }));
}

}  // namespace

// A game may tell of light that it keeps itself. Then the next one may well lie where the last one lay.
void test_same_address(Card& card) {
    const auto colour = [](Vec3 bright) {
        std::vector<Probe> probes = glow_of_walls();
        std::ranges::for_each(probes, [&](Probe& one) { one.light.fill(bright); });
        return ProbeLight(LightProbes{probe_box(), probes});
    };
    const ProbeLight red = colour({0.5F, 0, 0}), blue = colour({0, 0, 0.5F});
    const Eye& eye = kFront;
    const View view{.id = eye.id, .camera = camera_of(eye, 0), .width = eye.width, .height = eye.height};
    const auto picture = [&](CardRenderer& renderer, MeshId mesh, const ProbeLight& light) {
        Snapshot snapshot;
        snapshot.add({.at = kFar, .mesh = mesh});
        snapshot.probes = std::shared_ptr<const ProbeLight>(&light, [](const ProbeLight*) {});
        renderer.draw(snapshot, {&view, 1});
        return renderer.rgb(view.id);
    };
    CardRenderer renderer(card), other(card);
    const MeshId mesh = renderer.keep(ball(32)), same = other.keep(ball(32));
    std::optional<ProbeLight> here(red);
    const Picture first = picture(renderer, mesh, *here);
    here.emplace(blue);
    const Picture then = picture(renderer, mesh, *here);
    CHECK(then != first && then == picture(other, same, blue));
}

int main() {
    // As in card_views_test.cpp: without it mirrors change from run to run on AMD cards, whoever draws them.
    setenv("ACO_DEBUG", "force-waitcnt", 1);
    share_programs = true;
    std::string why;
    const std::unique_ptr<Card> card = Card::open(Desktop::none, why, true);
    if (!card) {
        std::println("skipped: {}", why);
        return kSkipped;
    }
    keep_driver_loaded();
    const std::vector<Picture> before = test_old_twins(*card);
    test_as_before(*card, before, "snapshots against the old calls", {});
    test_as_before(*card, before, "all gone before the picture is drawn", {.tidy_early = true});
    test_as_before(*card, before, "added in another order", {.shuffled = 77});
    test_little_work(*card);
    test_exchange(*card, before);
    test_two_views(*card);
    test_kept_order(*card);
    test_unknown_part(*card);
    test_mistakes(*card);
    test_same_address(*card);
}
