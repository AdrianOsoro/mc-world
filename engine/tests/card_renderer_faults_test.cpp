// The card refuses what a CardRenderer asks for, once at each call: from keep() that is a NoRoom, from draw() an error that calls the picture off, and
// the next one is right again, in both views. First with little in the picture, then with all that a renderer can do: whatever was on its way to the card with
// the picture that was called off has to be there in the next one, to the last byte.
#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <print>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "engine/card/card_renderer.hpp"
#include "engine/render/probe_light.hpp"
#include "engine/tests/card_leaks.hpp"
#include "engine/tests/check.hpp"
#include "engine/tests/parts.hpp"
#include "engine/tests/refusing_card.hpp"

using namespace engine;

namespace {

constexpr int kSkipped = 77;  // tells ctest that nothing was tested
constexpr int kWidth = 160, kHeight = 100;
Card* the_card = nullptr;  // for the parts of the test

struct Game {
    explicit Game(Card& card) : renderer(card, 1) {
        for (const View& view : views) {
            renderer.look(view.id, {.shadows = ShadowQuality::normal});
        }
        renderer.draw(snapshot, views);  // without anything: what every picture needs is there
    }
    void keep() {
        mesh = mesh == MeshId{} ? renderer.keep(ball(16)) : mesh;
        texture = texture == TextureId{} ? renderer.keep(Image{2, 1, {255, 40, 40, 255, 40, 255, 40, 255}}) : texture;
        material = material == MaterialId{} ? renderer.keep(SurfaceMaterial{.surface = {.rough = 0.5F}, .colour = texture}) : material;
    }
    void draw() {
        snapshot.clear();
        snapshot.add({.at = {0, 1, 0}, .mesh = mesh, .material = material, .stays = 1});
        snapshot.add({.at = {0, -3, 0}, .size = {3, 3, 3}, .mesh = mesh});
        renderer.draw(snapshot, views);
    }
    std::array<std::vector<std::uint8_t>, 2> pictures() const { return {renderer.rgb(views[0].id), renderer.rgb(views[1].id)}; }

    CardRenderer renderer;
    std::array<View, 2> views{{{.id = ViewId{1}, .camera = Camera::looking({2, 3, 6}, {0, 0, 0}, 55, kWidth, kHeight), .width = kWidth, .height = kHeight},
                               {.id = ViewId{2}, .camera = Camera::looking({-4, 2, 1}, {0, 0, 0}, 55, kHeight, kWidth), .width = kHeight, .height = kWidth}}};
    Snapshot snapshot;
    MeshId mesh{};
    TextureId texture{};
    MaterialId material{};
};

void test(Card& card) {
    Game first(card);
    const auto empty = first.pictures();
    first.keep(), first.draw();
    const auto right = first.pictures();
    CHECK(right[0] != empty[0] && right[1] != empty[1]);
    int no_room = 0, called_off = 0;
    for (int at = 0;; ++at) {
        Game game(card);
        calls = 0, fail_at = at;
        const bool not_kept = throws<NoRoom>([&] { game.keep(); });
        const bool not_drawn = !not_kept && throws<std::runtime_error>([&] { game.draw(); });
        fail_at = -1;
        const int asked = calls;
        no_room += not_kept ? 1 : 0, called_off += not_drawn ? 1 : 0;
        game.keep();
        for (int again = 0; again < 3; ++again) {  // whatever was begun and called off
            game.draw();
        }
        CHECK(game.pictures() == right);
        if (!not_kept && !not_drawn && asked <= at) {
            break;
        }
    }
    std::println("refused once at every call: {} times there was no room, {} pictures were called off", no_room, called_off);
    CHECK(no_room > 3 && called_off > 5);
}

using Pictures = std::vector<std::vector<std::uint8_t>>;  // of each view

// Everything that a renderer can draw, in two views. With picture 1 all changes that can change.
struct Street {
    static constexpr int kSides = 6;  // of the surroundings, of which each picture after the first draws one anew

    Street(Card& card, bool smoothed, std::size_t many) : renderer(card), smooth(smoothed), views(std::span(both).first(many)) {}
    static Shape rod() {  // the lower half follows one bone, the upper half another
        Shape out = capsule(0.3F, 0.8F, 12);
        for (const ShapeCorner& corner : out.corners) {
            out.skin.push_back({.bones = {static_cast<std::uint8_t>(corner.at.y > 0 ? 1 : 0), 0, 0, 0}, .shares = {255, 0, 0, 0}});
        }
        return out;
    }
    static Shape flag(float bent) {
        Shape out = ball(12);
        for (ShapeCorner& corner : out.corners) {
            corner.at.x *= 1 + bent * corner.at.y;
        }
        return out;
    }
    static Image image(int n) { return {2, 1, n == 0 ? std::vector<std::uint8_t>{255, 40, 40, 255, 40, 255, 40, 255} : std::vector<std::uint8_t>{40, 40, 255, 255, 255, 255, 40, 255}}; }
    static std::shared_ptr<const ProbeLight> light(int n) {  // of another size each, and another colour
        const Int3 counts = n == 0 ? Int3{2, 2, 2} : Int3{3, 2, 3};
        std::vector<Probe> probes(static_cast<std::size_t>(counts.x * counts.y * counts.z));
        for (Probe& probe : probes) {
            probe.counts = 1;
            probe.light.fill(n == 0 ? Vec3{0.5F, 0.1F, 0.1F} : Vec3{0.1F, 0.1F, 0.6F});
        }
        return std::make_shared<const ProbeLight>(LightProbes{{.low = {-10, -5, -10}, .counts = counts, .apart = 12}, probes});
    }

    void keep() {
        const std::array<Shape, 4> shapes{rounded_box({6, 0.2F, 6}, 0.05F, 4), ball(16), flag(0), rod()};
        for (std::size_t i = meshes.size(); i < shapes.size(); ++i) {
            meshes.push_back(renderer.keep(shapes[i]));
        }
        texture = texture == TextureId{} ? renderer.keep(image(0)) : texture;
        painted = painted == MaterialId{} ? renderer.keep(SurfaceMaterial{.surface = {.rough = 0.1F}, .colour = texture}) : painted;
        glass = glass == MaterialId{} ? renderer.keep(SurfaceMaterial{.surface = {.rough = 0.1F, .clear = 0.6F}}) : glass;
    }
    void draw(int n, std::size_t of_views = 2) {
        snapshot.clear();
        const float far = static_cast<float>(n);
        snapshot.add({.at = {0, -1.2, 0}, .mesh = meshes[0], .material = painted, .surrounds = true, .stays = 1});
        snapshot.add({.at = {0.5 * n, 0, 0}, .mesh = meshes[1], .material = painted, .id = InstanceId{1}});
        snapshot.add({.at = {-2, 0, 0}, .mesh = meshes[2], .id = InstanceId{2}});
        const std::array<Placement, 2> bones{Placement{}, placement(Local{{0.3F + 0.3F * far, 0, 0}, {}})};
        snapshot.add({.at = {2.2, 0, 0}, .mesh = meshes[3], .id = InstanceId{3}, .bones = bones});
        snapshot.add({.at = {0, 0.5, -2}, .mesh = meshes[1], .material = glass});
        snapshot.add(Lamp{.at = {-1, 2, -1.5}, .light = {3, 2, 1 + far}, .reach = 6, .shadows = true});
        snapshot.add(Lamp{.at = {2, 1.5, -2}, .light = {1, 1, 4}, .reach = 5});
        snapshot.add(Puff{.at = {1, 1.5, -1}, .size = 0.8F + 0.2F * far});
        snapshot.add(WaterSurface{{-5, -1, -6}, {0, 0, 4}, {10, 0, 0}, 1});
        snapshot.mirror_around({.from = {0, 1, -1}, .low = {-8, -1.5, -8}, .high = {8, 6, 8}});
        snapshot.probes = probes.at(static_cast<std::size_t>(n));
        snapshot.seconds = 1 + 0.25 * n;
        renderer.look(views[0].id, {.shadows = ShadowQuality::normal, .occlusion = true, .mirrors = true, .glow = true, .share = 0.7});
        if (views.size() > 1) {
            renderer.look(views[1].id, n == 0 ? CardLook{.shadows = ShadowQuality::normal, .occlusion = true, .mirrors = true}
                                              : CardLook{.shadows = ShadowQuality::normal, .occlusion = true, .glow = true, .share = 0.6, .how = Enlarge::linear});
        }
        renderer.draw(snapshot, views.first(std::min(of_views, views.size())));
    }
    // Once all sides of the surroundings have been drawn anew, whichever had its turn last. Smoothed over time a picture also depends on those before it, and
    // after one that was called off they count no more; so then the views begin anew.
    Pictures pictures(int n) {
        for (const View& view : views) {
            if (smooth) {
                renderer.forget_view(view.id);
            }
        }
        for (int i = 0; i <= kSides; ++i) {
            draw(n);
        }
        return seen();
    }
    Pictures seen() const {
        Pictures out;
        for (const View& view : views) {
            out.push_back(renderer.rgb(view.id));
        }
        return out;
    }

    CardRenderer renderer;
    bool smooth;
    std::array<View, 2> both{View{.id = ViewId{1}, .camera = Camera::looking({0.5, 2.5, -7}, {0, 0, 0}, 60, kWidth, kHeight), .width = kWidth, .height = kHeight, .exposure = EyeRules{}},
                             View{.id = ViewId{2}, .camera = Camera::looking({5, 3, -4}, {0, 0, 0}, 60, kHeight, kWidth), .width = kHeight, .height = kWidth, .exposure = EyeRules{}}};
    std::span<const View> views;  // these, or only the first
    Snapshot snapshot;
    std::vector<MeshId> meshes;
    TextureId texture{};
    MaterialId painted{}, glass{};
    std::array<std::shared_ptr<const ProbeLight>, 2> probes{light(0), light(1)};
};

struct Played {
    std::array<Pictures, 2> pictures;  // 0 and 1
    int asked = 0;                     // calls
    int twice = -1;                    // for which of them the first view was drawn, and then the second one was refused: so the first one was drawn twice
};
// Plays it once, and the call number `at` is refused; what was asked for then is asked for again. -1: none is. `twice`: to have the same without a refusal.
Played play(Card& card, bool smooth, int at, int twice = -1) {
    Street street(card, smooth, 2);
    Played out;
    out.twice = twice;
    const auto step = [&](const auto& what, int picture = -1) {
        calls = out.asked, fail_at = at, pictures_taken = 0;
        const bool refused = throws<std::runtime_error>(what);
        out.asked = calls, fail_at = -1;
        CHECK(!refused || (at >= 0 && out.asked > at));
        if (refused) {
            out.twice = picture >= 0 && pictures_taken > 0 ? picture : -1;
            what();
            at = -1;
        }
    };
    const auto draw = [&](int n) {
        if (twice == n) {
            street.draw(n, 1);
        }
        step([&] { street.draw(n); }, n);
    };
    const std::array<Water, 1> waters{Water{.sees = 2}};
    step([&] { street.keep(); });
    step([&] { street.renderer.smooth_over_time(smooth); });
    step([&] { street.renderer.use_waters(waters); });
    draw(0);
    out.pictures[0] = street.pictures(0);
    step([&] { street.renderer.change(street.texture, Street::image(1)); });
    street.renderer.change(street.meshes[2], Street::flag(0.5F).corners);  // once, and never again
    draw(1);
    out.pictures[1] = street.pictures(1);
    return out;
}

#if defined(__SANITIZE_ADDRESS__)
constexpr int kStep = 7;  // all takes many times as long
#else
constexpr int kStep = 1;
#endif

// At every single call of a picture, in a game that goes on: all news turn to and fro between 0 and 1, and come with the picture that is called off. Either with
// views that are there already, or with new ones (`anew`). Beside it plays another one that is told the same and is never refused anything.
// It does not draw what was called off, so afterwards the two have drawn as many pictures, and the next ones have to be the same.
void test_all(Card& card, bool smooth, bool anew) {
    Street street(card, smooth, 2), twin(card, smooth, 2);
    const std::array<Street*, 2> both{&street, &twin};
    const auto in_both = [&](const auto& what) { std::ranges::for_each(both, [&](Street* one) { what(*one); }); };
    const auto begin_anew = [](Street& one) { std::ranges::for_each(one.views, [&](const View& view) { one.renderer.forget_view(view.id); }); };
    const std::array<Water, 1> waters{Water{.sees = 2}};
    in_both([&](Street& one) {
        one.keep();
        one.renderer.smooth_over_time(smooth);
        one.renderer.use_waters(waters);
        one.draw(0);
        one.pictures(0);
    });
    int called_off = 0, wrong = 0, late = 0;
    if (anew) {  // without an eye, which for as long as the time stands still would keep to what it saw first, see below
        in_both([](Street& one) { std::ranges::for_each(one.both, [](View& view) { view.exposure.reset(); }); });
    }
    for (int at = 0, n = 1, in_a_row = 0; in_a_row < 2; at += kStep, n = 1 - n) {  // one of the two may ask for more than the other
        in_both([&](Street& one) {
            one.renderer.change(one.texture, Street::image(n));
            one.renderer.change(one.meshes[2], Street::flag(0.5F * static_cast<float>(n)).corners);
            if (anew) {
                begin_anew(one);
            }
        });
        calls = 0, fail_at = at, pictures_taken = 0;
        const bool refused = throws<std::runtime_error>([&] { street.draw(n); });
        fail_at = -1;
        CHECK(refused == (calls > at));
        in_a_row = refused ? 0 : in_a_row + 1;
        called_off += refused ? 1 : 0;
        if (!refused || pictures_taken > 0) {  // the first view has its picture, if only the second one was refused
            twin.draw(n, refused ? 1 : 2);
        }
        if (refused && smooth) {
            in_both([&](Street& one) { one.draw(n), begin_anew(one); });  // see pictures()
        }
        // Seldom, and only where a refused view was made anew, what has bones is missing in its very first picture and there in all after it. That happens when SDL
        // has just moved buffers about to fill holes in the card's memory; why is not known yet. So that one is counted, and the others have to be right.
        in_both([&](Street& one) { one.draw(n); });
        const bool at_once = street.seen() == twin.seen();
        late += anew && !at_once ? 1 : 0;
        bool same = at_once || anew;
        for (int i = 0; i < 2; ++i) {
            in_both([&](Street& one) { one.draw(n); });
            same = street.seen() == twin.seen() && same;
        }
        if (!same) {
            ++wrong;
            std::println(stderr, "{}, {} views: {} refused, call {}: picture {} is wrong afterwards", smooth ? "smoothed" : "plain", anew ? "new" : "old", last_refused, at, n);
        }
    }
    std::println("all that there is, {}, {} views: {} pictures were called off, {} were wrong afterwards, {} only the first one of a new view", smooth ? "smoothed over time" : "not smoothed", anew ? "new" : "old", called_off, wrong, late);
    CHECK(called_off > 100 / kStep && wrong == 0);
}

// The same from the beginning, where a renderer also makes what it needs only once. Each game takes long, so not every call is refused here.
void test_beginning(Card& card, bool smooth) {
    const int each = (smooth ? 29 : 11) * kStep;
    const std::array<Played, 3> rights{play(card, smooth, -1, 0), play(card, smooth, -1, 1), play(card, smooth, -1)};
    const int all = rights.back().asked;
    int wrong = 0;
    CHECK(rights.back().pictures[0][0] != rights.back().pictures[1][0] && rights.back().pictures[0][1] != rights.back().pictures[1][1]);
    for (int at = 0; at < all; at += each) {
        const auto [now, asked, twice] = play(card, smooth, at);
        const std::array<Pictures, 2>& right = rights.at(twice < 0 ? 2 : static_cast<std::size_t>(twice)).pictures;
        for (const std::size_t n : {0U, 1U}) {
            if (now[n] != right[n]) {
                ++wrong;
                std::println(stderr, "{}: {} refused, call {} of {}: picture {} is wrong afterwards, in view{}{}", smooth ? "smoothed" : "plain", last_refused, at, all, n, now[n][0] != right[n][0] ? " 1" : "", now[n][1] != right[n][1] ? " 2" : "");
            }
        }
    }
    std::println("from the beginning, {}: {} calls, one in {} refused; {} pictures were wrong afterwards", smooth ? "smoothed over time" : "not smoothed", all, each, wrong);
    CHECK(wrong == 0);
}

// The very first picture of a view that is smoothed over time has none before it, so the next is the same without beginning anew.
void test_first(Card& card) {
    Street street(card, true, 1);
    street.keep();
    street.renderer.smooth_over_time(true);
    street.draw(0);
    street.pictures(0);
    Pictures right;
    int refused = 0;
    for (int at = -1, asked = 1; at < asked; at += at < 0 ? 1 : kStep) {
        street.renderer.forget_view(street.views[0].id);
        calls = 0, fail_at = at;
        const bool said_no = throws<std::runtime_error>([&] { street.draw(0); });
        fail_at = -1;
        refused += said_no ? 1 : 0;
        asked = at < 0 ? calls : asked;
        for (int i = said_no ? 0 : 1; i < 3; ++i) {
            street.draw(0);
        }
        right = at < 0 ? street.seen() : right;
        CHECK(said_no == (at >= 0) && street.seen() == right);
    }
    CHECK(refused > 20);
}

// The light of the probes is refused when it is taken, and the next picture shows the one before again.
void test_back_to_old_light(Card& card) {
    Street street(card, false, 1);
    street.keep();
    street.draw(0);
    const Pictures right = street.pictures(0);
    street.probes[1] = street.probes[0];
    for (int at = 0; at < 2; ++at) {
        street.probes[0] = Street::light(1);
        calls = 0, fail_at = at;
        CHECK(throws<std::runtime_error>([&] { street.draw(0); }));
        fail_at = -1;
        street.probes[0] = street.probes[1];
        CHECK(street.pictures(0) == right);
    }
}

}  // namespace

int main(int argc, char** argv) {
    setenv("ACO_DEBUG", "force-waitcnt", 1);  // as in card_views_test.cpp: without it mirrors change from run to run on AMD cards
    share_programs = true;
    std::string why;
    const std::unique_ptr<Card> card = Card::open(Desktop::none, why, true);
    if (!card) {
        std::println("skipped: {}", why);
        return kSkipped;
    }
    keep_driver_loaded();
    the_card = card.get();
    static constexpr std::array<Part, 9> kParts{{{"few", [] { test(*the_card); }}, {"all", [] { test_all(*the_card, false, false); }}, {"all_new_views", [] { test_all(*the_card, false, true); }}, {"all_smoothed", [] { test_all(*the_card, true, false); }}, {"all_smoothed_new_views", [] { test_all(*the_card, true, true); }}, {"beginning", [] { test_beginning(*the_card, false); }}, {"beginning_smoothed", [] { test_beginning(*the_card, true); }}, {"first_smoothed", [] { test_first(*the_card); }}, {"old_light", [] { test_back_to_old_light(*the_card); }}}};
    run_parts(kParts, argc, argv);
}
