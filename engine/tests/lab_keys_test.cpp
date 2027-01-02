// The keys of the lab, pressed one after the other in the real main loop, but with a window, a painter and a clock of the test.
#include <unistd.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <format>
#include <memory>
#include <print>
#include <string>
#include <vector>

#include "engine/app/loop.hpp"
#include "engine/platform/bindings.hpp"
#include "engine/tests/check.hpp"
#include "engine/tests/fake_stage.hpp"
#include "engine/tests/parts.hpp"
#include "engine/tools/lab/lab.hpp"

using namespace engine;

namespace {

// What the window would make of this key. So a key that the table gives to something else is noticed too.
Actions press(std::string_view key) {
    Actions out;
    if (key.starts_with("key ") && key.size() == 5 && key[4] >= '1' && key[4] <= '9') {
        out.slot = key[4] - '1';
        return out;
    }
    if (key.starts_with("scene ")) {  // by its number, for there are more than keys
        out.slot = std::stoi(std::string(key.substr(6))) - 1;
        return out;
    }
    if (key == "wheel") {
        out.scroll = 1;
        return out;
    }
    const Bindings usual(lab::kKeys);
    bool found = false;
    for (std::size_t i = 0; i < usual.controls(); ++i) {
        const auto control = static_cast<Control>(i);
        if (std::ranges::contains(usual.of(control), std::string(key))) {
            out.pressed[i] = out.held[i] = found = true;
        }
    }
    CHECK(found);
    out.forward = out.is_held(Control::forward) ? 1.0F : 0.0F;
    return out;
}

struct Seen {  // after a picture
    std::string scene;
    int steps = 0;
    std::uint64_t state = 0;
    std::size_t boxes = 0;  // of the words
};

// Plays the lab with one key for each frame, "" for none, and says what was seen each time. `frame`: seconds each of them takes.
std::vector<Seen> play(const std::vector<std::string>& keys, double frame = 1.0 / 60, const LoopRules& rules = {}) {
    FakeStage stage;
    FakeClock clock;
    clock.frame = frame;
    Jobs jobs(1);
    Errands errands(0);
    Loop loop(stage, clock, jobs, errands, rules);
    const lab::Options options;
    const lab::Lab* game = nullptr;
    std::vector<Seen> seen;
    std::size_t next = 0;
    const auto prepare = [&] {
        const std::string key = next < keys.size() ? keys[next] : "key Escape";  // Escape leaves, as nothing holds the mouse
        ++next;
        stage.opened.next = key.empty() ? Actions{} : press(key);
    };
    stage.on_show = [&] {
        seen.push_back({std::string(game->scene()), game->steps(), game->state(), stage.boxes});
        prepare();
    };
    prepare();
    CHECK(loop.run([&](Host& host) {
        auto made = std::make_unique<lab::Lab>(host, options);
        game = made.get();
        return made;
    }) == 0);
    CHECK(seen.size() == keys.size());
    return seen;
}

void test_stand_still() {
    // Each frame is as long as three steps, so that one step more than wanted would be seen.
    const std::vector<Seen> seen = play({"", "", "", "key P", "", "", "key O", "", "key O", "key P", "", ""}, 3.0 / 60);
    const int before = seen[2].steps;
    CHECK(before > 3);
    for (const std::size_t still : {3, 4, 5}) {
        CHECK(seen[still].steps == before && seen[still].state == seen[2].state);
    }
    CHECK(seen[6].steps == before + 1 && seen[7].steps == before + 1 && seen[8].steps == before + 2);
    CHECK(seen[6].state != seen[5].state && seen[7].state == seen[6].state);
    CHECK(seen[9].steps > before + 2 && seen[11].steps > seen[9].steps);  // P once more: it goes on
    // O while the world moves: it stands still after that step.
    const std::vector<Seen> moving = play({"", "", "key O", "", ""}, 3.0 / 60);
    CHECK(moving[2].steps == moving[1].steps + 1 && moving[4].steps == moving[2].steps);
}

// Two presses of the comma: a quarter as fast. The world is the same after as many steps, and the full stop leads back.
void test_slow_motion() {
    std::vector<std::string> keys{"key ,", "key ,"};
    keys.insert(keys.end(), 40, "");
    const std::vector<Seen> slow = play(keys), usual = play(std::vector<std::string>(42, ""));
    const int steps = slow.back().steps;
    CHECK(steps >= 9 && steps <= 12 && usual.back().steps >= 40);
    const auto same = std::ranges::find(usual, steps, &Seen::steps);
    CHECK(same != usual.end() && same->state == slow.back().state);
    keys.insert(keys.end(), {"key .", "key ."});
    keys.insert(keys.end(), 40, "");
    CHECK(play(keys).back().steps >= steps + 39);
}

void test_again() {
    // Standing still, so that the steps can be counted: from the start and three steps, twice. After each O comes a frame without a key,
    // because no step may be due yet in the one with the key; it is then made in the next.
    const std::vector<Seen> seen = play({"key P", "key R", "key O", "", "key O", "", "key O", "", "key R", "key O", "", "key O", "", "key O", ""});
    CHECK(seen[1].steps == 0 && seen[7].steps == 3 && seen[8].steps == 0 && seen[14].steps == 3);
    CHECK(seen[8].state == seen[1].state && seen[14].state == seen[7].state && seen[7].state != seen[1].state);
}

void test_scenes() {
    const std::vector<Seen> seen = play({"", "key 3", "key 2", "key 1", std::format("scene {}", lab::scenes().size() + 1), "", "key 9", ""});
    const auto name = [](std::size_t i) { return lab::scenes().at(i)->name; };
    CHECK(lab::scenes().size() >= 3 && seen[0].scene == name(0));
    // 2 and then 1 is 21, once there are so many: see below.
    const auto third = name(lab::scenes().size() >= 21 ? 20 : 0);
    CHECK(lab::scenes().size() < 32 && seen[1].scene == name(2) && seen[2].scene == name(1) && seen[3].scene == third);
    CHECK(seen[4].scene == third && seen[4].steps >= seen[3].steps && seen[5].steps > seen[3].steps);  // nothing happens
    if (lab::scenes().size() >= 9) {
        CHECK(seen[6].scene == name(8) && seen[6].steps <= seen[5].steps && seen[7].scene == name(8));  // the ninth, from its beginning, and it stays
    } else {
        CHECK(seen[6].scene == third && seen[6].steps >= seen[5].steps);
    }
    CHECK(play({"wheel"})[0].scene == name(1));
    // Two digits soon after one another are one number; later the second one stands alone, and so does one that would lead to no scene.
    if (lab::scenes().size() >= 12) {
        const std::vector<Seen> typed = play({"key 1", "", "key 2", "key 2", "key 1", "key 0", "", "key 0"});
        CHECK(typed[0].scene == name(0) && typed[2].scene == name(11) && typed[3].scene == name(1) && typed[4].scene == name(lab::scenes().size() >= 21 ? 20 : 0));
        CHECK(lab::scenes().size() >= 21 || (typed[5].scene == name(9) && typed[7].scene == name(9) && typed[7].steps > typed[5].steps));
        std::vector<std::string> slowly(70);
        slowly.front() = "key 1", slowly.back() = "key 2";
        CHECK(play(slowly).back().scene == name(1));
    }
    // N reaches all of them, one after another, and then the first again.
    const std::vector<Seen> round = play(std::vector<std::string>(lab::scenes().size(), "key N"));
    for (std::size_t i = 0; i < round.size(); ++i) {
        CHECK(round[i].scene == name((i + 1) % round.size()));
    }
}

// C sits in the red car, and then W drives it. It also puts one in the place of someone who walks. Where there is nothing to drive, C does nothing.
void test_take_part() {
    const auto after = [](std::string_view scene, const std::string& first, const std::string& then) {
        const auto found = std::ranges::find(lab::scenes(), scene, [](const lab::SceneEntry* entry) { return entry->name; });
        CHECK(found != lab::scenes().end());
        std::vector<std::string> keys{std::format("scene {}", found - lab::scenes().begin() + 1), first};
        keys.insert(keys.end(), 60, then);
        return play(keys).back();
    };
    const Seen alone = after("Cars", "", ""), looks_on = after("Cars", "", "key W"), rolls = after("Cars", "key C", ""), drives = after("Cars", "key C", "key W");
    CHECK(alone.steps > 50 && alone.steps == drives.steps);
    CHECK(alone.state == looks_on.state && alone.state != rolls.state && rolls.state != drives.state && alone.state != drives.state);
    const std::uint64_t stands = after("Climb and swim", "key C", "").state, walks = after("Climb and swim", "key C", "key W").state, ducks = after("Climb and swim", "key C", "key Left Ctrl").state;
    CHECK(after("Climb and swim", "", "").state != stands && stands != walks && stands != ducks);
    CHECK(after("Falling boxes", "key C", "key W").state == after("Falling boxes", "", "").state);
}

void test_words() {
    const std::vector<Seen> seen = play({"key P", "key F1", "", "key F1", "key F3", "key F3"});
    CHECK(seen[1].boxes > seen[0].boxes + 50 && seen[2].boxes == seen[1].boxes);  // the letters of the keys
    CHECK(seen[3].boxes == seen[0].boxes && seen[4].boxes == 0 && seen[5].boxes == seen[0].boxes);
}

// Every scene, two seconds and a half of each, in a file of its own, played again with more threads. Three runs share them: this is every third, from `first` on.
void test_recording(std::size_t first) {
    constexpr int kFrames = kWatched ? 40 : 150;
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / ("lab_keys_test_" + std::to_string(getpid()));
    std::filesystem::create_directories(folder);
    LoopRules rules{.title = "Lab", .actions = lab::kKeys, .record = folder / "lab.game"};
    std::vector<std::size_t> chosen;
    for (std::size_t scene = first; scene < lab::scenes().size(); scene += 3) {
        chosen.push_back(scene);
    }
    // From the last to the first: 2 and soon after it 5 would be scene 25, but 5 and then 2 can only be two scenes. Only the scene that the lab opens with
    // stays in front: no key asks for it, for what is recorded from the start begins in another way than what a new scene begins.
    const bool opens = chosen.front() == 0;
    std::ranges::reverse(chosen.begin() + (opens ? 1 : 0), chosen.end());
    std::vector<std::string> keys;
    for (const std::size_t scene : chosen) {
        keys.push_back(scene == 0 ? "" : std::format("scene {}", scene + 1));
        keys.insert(keys.end(), kFrames, "");
    }
    const std::vector<Seen> seen = play(keys, 1.0 / 60, rules);
    rules.record.clear();
    for (std::size_t i = 0; i < chosen.size(); ++i) {
        FakeStage stage;
        FakeClock clock;
        Jobs jobs(4);
        Errands errands(0);
        Loop loop(stage, clock, jobs, errands, rules);
        const lab::Options options;  // the first scene: the recording says which it was
        std::unique_ptr<Seen> last;
        struct Watched final : lab::Lab {
            Watched(Host& host, const lab::Options& wanted, std::unique_ptr<Seen>& to) : Lab(host, wanted), last(to) {}
            ~Watched() override { last = std::make_unique<Seen>(Seen{std::string(scene()), steps(), state()}); }
            std::unique_ptr<Seen>& last;
        };
        const std::size_t file = opens ? i + 1 : i + 2;  // in the first one is what the lab opens with, until a key asks for another scene
        CHECK(loop.replay([&](Host& host) { return std::make_unique<Watched>(host, options, last); }, folder / (file == 1 ? "lab.game" : std::format("lab_{}.game", file))) == 0);
        const Seen& then = seen[i * (kFrames + 1) + kFrames];
        std::println("{}: {} steps and {:016x} then, {} and {:016x} again", then.scene, then.steps, then.state, last->steps, last->state);
        CHECK(last->scene == lab::scenes()[chosen[i]]->name && last->scene == then.scene && last->steps == then.steps && last->steps > kFrames * 4 / 5 && last->state == then.state);
    }
    std::filesystem::remove_all(folder);
}

}  // namespace

int main(int argc, char** argv) {
    static constexpr std::array<Part, 9> kParts{{{"recording_1", [] { test_recording(0); }}, {"recording_2", [] { test_recording(1); }}, {"recording_3", [] { test_recording(2); }}, {"stand_still", test_stand_still}, {"slow_motion", test_slow_motion}, {"again", test_again}, {"scenes", test_scenes}, {"take_part", test_take_part}, {"words", test_words}}};
    run_parts(kParts, argc, argv);
    std::println("the lab's keys: all good");
}
