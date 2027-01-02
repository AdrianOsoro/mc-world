// The graphics card is lost while a game runs in engine::run(). The program must end with kFailed and say why in one line of its
// log, and the game's destructor must still save. The game is written down meanwhile, and can be played again up to the step it had come to.
// card_faults_test.cpp does the same to the painter and the window alone.
//
//   once        one single thing that SDL is asked for is refused, each in a game of its own
//   for_ever    and everything after it, as when the card is lost
//
// After the word comes which quarter of the calls: 1 to 4. ctest runs them side by side.
#include "engine/app/run.hpp"

#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <print>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "engine/base/quietly.hpp"
#include "engine/change/world_save.hpp"
#include "engine/tests/card_leaks.hpp"
#include "engine/tests/check.hpp"
#include "engine/tests/refusing_card.hpp"
#include "engine/tests/waves.hpp"

using namespace engine;

namespace {

constexpr int kLeft = 3;            // what the game says when it leaves by itself
constexpr std::uint8_t kSteps = 6;  // it leaves after these

const std::filesystem::path kFolder = std::filesystem::temp_directory_path() / ("engine_run_faults_test_" + std::to_string(getpid()));

struct Seen {  // outlives the game
    bool began = false, ended = false;
    std::uint8_t steps = 0;
};

// Uses the card in each step for something else, and saves how far it came.
class Saving final : public Game, public Recordable {
public:
    Saving(Host& host, Seen& seen) : host_(host), seen_(seen), save_(kFolder / "world", 32) {
        keep_driver_loaded();
        host_.painter().use_materials(kMaterials);
        seen_.began = true;
    }
    ~Saving() override {
        quietly("saving", [&] {
            save_.keep("steps", Bytes{seen_.steps});
            if (const std::string problem = save_.save(); !problem.empty()) {
                throw std::runtime_error(problem);
            }
        });
        seen_.ended = true;
    }
    void write_start(ByteWriter&) const override {}
    void begin_as(ByteReader&) override {}
    std::uint64_t fingerprint() const override { return seen_.steps; }
    void step(const Actions&) override {
        ++seen_.steps;
        try {
            items_.push_back({host_.painter().keep(mesh_), {seen_.steps * 40.0, 0, 0}});
        } catch (const NoRoom&) {  // the one thing that a game can do without
        }
        if (seen_.steps == 4 && !items_.empty()) {
            host_.painter().forget(items_.front().mesh);
            items_.erase(items_.begin());
        }
        if (seen_.steps == kSteps) {
            host_.take_picture([](int width, int height, std::span<const std::uint8_t> rgb) { CHECK(rgb.size() == 3 * static_cast<std::size_t>(width * height)); });
            host_.leave(kLeft);
        }
    }
    void draw(Picture& picture, double) override {
        picture.camera = Camera::looking({10, 20, -30}, {40, 0, 20}, 80, picture.width, picture.height);
        picture.items = items_;
        picture.casters.items = items_;
        picture.edges = BoxEdges{{0, 0, 0}, {1, 1, 1}};
        picture.flat.text(4, 4, 1, "a line", {240, 240, 240});
        picture.lines.line({0, 0, 0}, {0, 5, 0}, {255, 0, 0});
    }

private:
    Host& host_;
    Seen& seen_;
    WorldSave save_;
    const Mesh mesh_ = a_mesh(8);
    std::vector<DrawItem> items_;
};

// The lines of the only log in the folder that say an error.
std::vector<std::string> errors_in(const std::filesystem::path& logs) {
    std::vector<std::string> out;
    int files = 0;
    for (const auto& entry : std::filesystem::directory_iterator(logs)) {
        ++files;
        std::ifstream file(entry.path());
        for (std::string line; std::getline(file, line);) {
            if (line.contains(" ERROR ")) {
                out.push_back(line);
            }
        }
    }
    CHECK(files == 1);
    return out;
}

// Plays the game with this call refused, below 0 none, and looks at all that it leaves behind. Gives what run() returned.
int play(int refused, bool ever, std::set<std::string>& sentences) {
    std::filesystem::remove_all(kFolder);
    fail_at = refused;
    for_ever = ever;
    calls = 0;
    watch_refused = false;
    Seen seen;
    const AppRules rules{.title = "lost", .width = 200, .height = 120, .clouds = true, .glow = true, .shadows = true, .logs = kFolder / "logs", .record = kFolder / "game", .desktop = Desktop::none, .step_each_picture = true};
    const int code = run(rules, [&](Host& host) { return std::make_unique<Saving>(host, seen); });
    fail_at = -1;
    watch_refused = false;

    const std::vector<std::string> errors = errors_in(rules.logs);
    if (code == kLeft) {
        CHECK(errors.empty() && seen.steps == kSteps);
    } else {
        CHECK(errors.size() == 1);
        CHECK(errors[0].contains("the test refuses") || errors[0].contains(last_refused));  // the true reason, not a later one
        sentences.insert(errors[0].substr(errors[0].find(" ERROR ")));
    }
    CHECK(seen.began == seen.ended);
    if (seen.began) {
        const std::optional<Bytes> saved = WorldSave(kFolder / "world", 32).kept("steps");
        CHECK(saved && *saved == Bytes{seen.steps});
        // Also the step in which it ended is in the recording. Without a card nothing is refused.
        Seen again;
        CHECK(run({.title = "lost", .replay = rules.record}, [&](Host& host) { return std::make_unique<Saving>(host, again); }) == 0);
        CHECK(again.steps == seen.steps && again.ended);
    }
    CHECK(code == kLeft || code == kFailed || (code == kNoCard && !seen.began));  // the last: it was refused while the card was opened
    return code;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string_view part = argc > 1 ? argv[1] : "";
    CHECK(argc == 3 && (part == "once" || part == "for_ever"));
    const std::size_t quarter = std::stoul(argv[2]);
    CHECK(quarter >= 1 && quarter <= 4);
    leave_out_driver_that_takes_keys();
    std::set<std::string> sentences;
    std::string why;
    if (const std::unique_ptr<Card> card = Card::open(Desktop::none, why)) {
        keep_driver_loaded();  // while it is open: afterwards nobody knows its name
    } else {
        std::println("skipped: {}", why);
        return kNoCard;
    }
    CHECK(play(-1, false, sentences) == kLeft);
    const int all = calls;
    int went_on = 0, failed = 0, no_card = 0;
#if defined(__SANITIZE_ADDRESS__)
    constexpr int kEach = 5;  // each game takes many times as long
#else
    constexpr int kEach = 1;
#endif
    std::vector<int> refused;
    for (int at = 0; at < all; at += at < 3 ? 1 : kEach) {  // the first ones open the card
        refused.push_back(at);
    }
    const std::size_t from = refused.size() * (quarter - 1) / 4, to = refused.size() * quarter / 4;
    for (std::size_t i = from; i < to; ++i) {
        const int at = refused[i], code = play(at, part == "for_ever", sentences);
        ++(code == kLeft ? went_on : code == kFailed ? failed : no_card);
    }
    for (const std::string& sentence : sentences) {
        std::println("  {}", sentence);
    }
    std::println("{} calls of SDL, here {} of those from number {} to {}: {} games failed with a sentence, {} had no card, {} went on", all, to - from, refused[from], refused[to - 1], failed, no_card, went_on);
    CHECK(all > 60 && failed > static_cast<int>(to - from) / 2 && (quarter > 1 || no_card >= 2));
    CHECK(play(-1, false, sentences) == kLeft);  // nothing is left broken
    std::filesystem::remove_all(kFolder);
}
