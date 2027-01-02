// Files as they come from outside: cut off, changed, empty, missing, not to be read, and exchanged while the world is being
// loaded from them. The world has to go on: a region that cannot be read stays empty and is named once.
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <print>
#include <thread>

#include "engine/adapter/replica.hpp"
#include "engine/base/jobs.hpp"
#include "engine/base/timing.hpp"
#include "engine/change/world_save.hpp"
#include "engine/draw/software_painter.hpp"
#include "engine/measure/heap_refuse.hpp"
#include "engine/tests/check.hpp"
#include "engine/tests/dice.hpp"
#include "engine/view/land_changes.hpp"
#include "engine/view/loaded_land.hpp"

using namespace engine;
namespace fs = std::filesystem;

namespace {

Bytes read_whole(const fs::path& path) {
    const InputFile file(path);
    return file.read(0, file.size());
}
void write_raw(const fs::path& path, ByteView bytes) {
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

// Ground with everything a file can hold: sections of one kind, runs, grids with few and with many kinds, and notes.
Region small_region(int x, int z, int edge) {
    Region region;
    region.low = {x * edge, -16, z * edge};
    region.high = {x * edge + edge, 32, z * edge + edge};
    region.names = {"minecraft:air", "minecraft:stone", "minecraft:grass_block[snowy=false]", "minecraft:glass", "minecraft:oak_stairs[facing=north,half=bottom,shape=straight]"};
    for (int i = 0; i < 40; ++i) {
        region.names.push_back("minecraft:snow[layers=" + std::to_string(i % 8 + 1) + ",number=" + std::to_string(i) + "]");
    }
    const Box3 box = region.box();
    static Cells cells;
    Dice dice;
    for (std::size_t i = 0; i < box.size(); ++i) {
        const Int3 corner = box.place(i) * kSectionEdge;
        for (int cy = 0; cy < 32; ++cy) {
            for (int cz = 0; cz < 32; ++cz) {
                for (int cx = 0; cx < 32; ++cx) {
                    const int y = corner.y + cy, ground = ((corner.x + cx) / 9 + (corner.z + cz) / 7) % 5;
                    CellId id = y < region.low.y ? 0 : y < ground ? 1 : y == ground ? 2 : 0;
                    if (y > ground && y < 8 && box.place(i).x % 8 == 0 && box.place(i).z % 8 == 1 && dice.next(5) == 0) {
                        id = static_cast<CellId>(dice.next(static_cast<std::uint32_t>(region.names.size())));
                    }
                    cells[cell_index(cx, cy, cz)] = id;
                }
            }
        }
        region.sections.push_back(PackedSection::pack(cells));
    }
    region.notes = {{{region.low.x + 3, 5, region.low.z + 4}, {1, 2, 3}}, {{region.low.x + 9, 5, region.low.z + 4}, {}}};
    return region;
}

// Where the parts of a file lie, to change one and then make its checksum right again: so the change is not caught at the door.
struct Layout {
    static constexpr std::size_t kHead = 20;
    static std::uint64_t number(const Bytes& file, std::size_t at, std::size_t bytes) {
        std::uint64_t value = 0;
        for (std::size_t i = 0; i < bytes && at + i < file.size(); ++i) {
            value |= std::uint64_t{file[at + i]} << 8 * i;
        }
        return value;
    }
    static void put(Bytes& file, std::size_t at, std::size_t bytes, std::uint64_t value) {
        for (std::size_t i = 0; i < bytes && at + i < file.size(); ++i) {
            file[at + i] = static_cast<std::uint8_t>(value >> 8 * i);
        }
    }
    static void seal_head(Bytes& file) {
        const std::size_t length = std::min<std::size_t>(number(file, 8, 4), file.size() - kHead);
        put(file, 12, 8, checksum(ByteView(file).subspan(kHead, length)));
    }
    // Every section's entry in the head and its bytes. Follows the lengths that the file states.
    static void seal_sections(Bytes& file, std::size_t sections) {
        std::size_t at = kHead + 24;
        for (auto names = number(file, at, 4); names > 0; --names) {
            at += (at == kHead + 24 ? 4 : 0) + 2 + number(file, at + (at == kHead + 24 ? 4 : 0), 2);
        }
        std::size_t from = kHead + number(file, 8, 4);
        for (std::size_t i = 0; i <= sections; ++i, at += 12) {
            const std::size_t length = number(file, at, 4);
            if ((length > 0 || i == sections) && from + length <= file.size()) {
                put(file, at + 4, 8, checksum(ByteView(file).subspan(from, length)));
            }
            from += length;
        }
        seal_head(file);
    }
};

// Everything the engine does with a region once it has read it.
void use(const Region& region) {
    static Cells cells;
    for (const PackedSection& section : region.sections) {
        section.unpack(cells);
        for (const CellId id : cells) {
            CHECK(id < region.names.size() || id == kUnknown);
        }
        const SectionReader reader(section);
        for (std::size_t i = 0; i < kSectionCells; i += 1021) {
            CHECK(reader.at(i) == cells[i]);
        }
    }
}

void test_fuzz(const fs::path& folder) {
    const fs::path path = folder / "fuzz.vox";
    const Region region = small_region(0, 0, 64);
    save_region(path, region);
    const Bytes whole = read_whole(path);
    CHECK(whole.size() > 10'000);
    std::size_t refused = 0, read = 0;
    const auto try_it = [&](const Bytes& file) {
        write_raw(path, file);
        try {
            use(load_region(path));
            ++read;
        } catch (const std::runtime_error& error) {
            CHECK(std::strlen(error.what()) > 10 && std::strlen(error.what()) < 400);
            ++refused;
        }
    };
    heap::largest = 0;
    const std::size_t head_end = Layout::kHead + Layout::number(whole, 8, 4);
    // Cut off at every place in the head and at many behind it, by itself and with a checksum that fits.
    for (std::size_t length = 0; length < whole.size(); length += length < head_end ? 3 : 331) {
        Bytes cut(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(length));
        try_it(cut);
        if (length > Layout::kHead) {
            Layout::seal_head(cut);
            try_it(cut);
        }
    }
    CHECK(read == 0);  // a file that lacks even its last byte is noticed
    Dice dice;
    const auto one_of = [&](std::size_t from, std::size_t to) { return from + dice.next(static_cast<std::uint32_t>(to - from)); };
    // One bit wrong: always noticed.
    for (int i = 0; i < 3000; ++i) {
        Bytes file = whole;
        file[i % 2 == 0 ? one_of(0, head_end) : one_of(head_end, whole.size())] ^= static_cast<std::uint8_t>(1U << dice.next(8));
        try_it(file);
    }
    CHECK(read == 0);
    // The same behind checksums that are right, and numbers that lie: whatever is read then must at least be whole.
    for (int i = 0; i < 5000; ++i) {
        Bytes file = whole;
        for (std::uint32_t n = 1 + dice.next(3); n > 0; --n) {
            const std::size_t at = i % 2 == 0 ? one_of(8, head_end) : one_of(head_end, whole.size());
            constexpr std::uint64_t kLies[]{0, 1, 0x7f, 0xff, 0x100, 0x7fff, 0xffff, 0x10000, 0x7fffffff, 0x80000000, 0xffffffff, 0xffffffe0};
            if (dice.next(2) == 0) {
                Layout::put(file, at, 1U << dice.next(3), kLies[dice.next(std::size(kLies))]);
            } else {
                file[at] ^= static_cast<std::uint8_t>(1U << dice.next(8));
            }
        }
        Layout::seal_sections(file, region.sections.size());
        try_it(file);
    }
    std::println("{} damaged files refused, {} with a right checksum read; the largest piece of memory was {} bytes for files of {}", refused, read, heap::largest.load(), whole.size());
    CHECK(read > 100 && refused > 6'000);
    CHECK(heap::largest < 64'000'000);  // what a file claims is not believed

    // A start that is right and then five gigabytes of nothing (the disk does not really hold them).
    Bytes start(whole.begin(), whole.begin() + 200);
    Layout::put(start, 8, 4, 0xffffffff);
    write_raw(path, start);
    fs::resize_file(path, 5'000'000'000);
    heap::largest = 0;
    CHECK(throws<std::runtime_error>([&] { load_region(path); }));
    CHECK(heap::largest < 64'000'000);

    write_raw(path, {});
    CHECK(throws<std::runtime_error>([&] { load_region(path); }));
    fs::remove(path);
    CHECK(throws<std::runtime_error>([&] { load_region(path); }));
    fs::create_directory(path);
    CHECK(throws<std::runtime_error>([&] { load_region(path); }));
    fs::remove(path);
    // A pipe never says that it has ended: opening it must not wait for someone to write.
    CHECK(mkfifo(path.c_str(), 0600) == 0);
    CHECK(throws<std::runtime_error>([&] { load_region(path); }));
    fs::remove(path);
}

class CountingPainter : public Painter {
public:
    std::map<MeshHandle, std::size_t> kept;
    void use_materials(std::span<const Material> list) override {
        for (const Material& m : list) {
            CHECK(std::isfinite(m.red + m.green + m.blue + m.opacity) && m.red >= 0 && m.green >= 0 && m.blue >= 0);
        }
    }
    std::size_t room = std::numeric_limits<std::size_t>::max();  // corners
    std::size_t refused = 0;
    MeshHandle keep(const Mesh& mesh) override {
        if (corners() + mesh.vertices.size() > room) {
            ++refused;
            throw NoRoom("the painter is full");
        }
        kept[static_cast<MeshHandle>(next_)] = mesh.vertices.size();
        return static_cast<MeshHandle>(next_++);
    }
    void forget(MeshHandle mesh) override { CHECK(kept.erase(mesh) == 1); }
    void draw(const Camera&, std::span<const DrawItem>) override {}
    std::size_t corners() const {
        std::size_t sum = 0;
        for (const auto& [handle, count] : kept) {
            sum += count;
        }
        return sum;
    }

private:
    std::uint32_t next_ = 0;
};

const fs::path kColours = fs::path(PROJECT_DIR) / "config/block_colours.txt";
constexpr Place kEye{256, 20, 256};

LoadRules near_rules() {
    LoadRules rules;
    rules.full_detail = 64;
    rules.view = 700;
    return rules;
}

// All frames that `frames` says, with the errands done in between. Returns how many those were.
int run(WorldLoader& loader, Errands& errands, int frames, Place eye = kEye) {
    int done = 0;
    for (int i = 0; i < frames; ++i) {
        loader.update(eye, {});
        while (errands.run_one()) {
            ++done;
        }
    }
    return done;
}
std::string file_of(int x, int z) { return std::to_string(x) + "_" + std::to_string(z) + ".vox"; }

struct Folder {
    // All nine regions round the middle, or only the middle and two beside it, which is enough for many worlds one after another.
    explicit Folder(const fs::path& where, bool all = true) : path(where) {
        fs::remove_all(path);
        fs::create_directories(path);
        for (int z = -1; z <= 1; ++z) {
            for (int x = -1; x <= 1; ++x) {
                if (!all && (x < 0 || z < 0 || x + z > 1)) {
                    continue;
                }
                save_region(path / file_of(x, z), small_region(x, z, 512));
                good[{x, z}] = read_whole(path / file_of(x, z));
            }
        }
    }
    ~Folder() { fs::remove_all(path); }
    void repair(int x, int z) const {
        fs::remove_all(path / file_of(x, z));
        write_file(path / file_of(x, z), good.at({x, z}));
    }
    fs::path path;
    std::map<std::pair<int, int>, Bytes> good;
};

std::size_t corners_when_whole(const Folder& folder) {
    const Stopwatch watch;
    CountingPainter painter;
    Errands errands(0);
    replica::RegionFolder world(folder.path, kColours);
    WorldLoader loader(world, painter, errands, near_rules());
    run(loader, errands, 200);
    CHECK(loader.state().problems.empty());
    std::println("{} columns", loader.state().columns);
    std::println("the whole world has {} corners and is there after {:.1f} s", painter.corners(), watch.seconds());
    return painter.corners();
}

// One bad file must not spoil the others, whichever of them is read first.
void test_one_bad_region(const fs::path& place) {
    const Folder folder(place / "regions", false);
    const std::size_t whole = corners_when_whole(folder);
    fs::remove(folder.path / file_of(0, 0));
    const std::size_t without = corners_when_whole(folder);
    folder.repair(0, 0);
    CHECK(without > 1000 && without < whole);
    const auto spoil = [](auto change) {
        return [change](const fs::path& path) {
            Region region = load_region(path);
            change(region);
            save_region(path, region);
        };
    };
    const std::vector<std::pair<const char*, std::function<void(const fs::path&)>>> ways{
        {"empty", [](const fs::path& path) { write_raw(path, {}); }},
        {"not a region", [](const fs::path& path) { write_raw(path, Bytes(5000, 7)); }},
        {"no right to read", [](const fs::path& path) { fs::permissions(path, fs::perms::none); }},
        {"a folder", [](const fs::path& path) { fs::remove(path); fs::create_directory(path); }},
        {"another region's", [&](const fs::path& path) { write_raw(path, folder.good.at({0, 1})); }},
        {"does not begin with air", spoil([](Region& r) { std::swap(r.names[0], r.names[1]); })},
        {"no names", spoil([](Region& r) { r.names.clear(); r.sections.assign(r.sections.size(), PackedSection(kUnknown)); })},
        {"names that are none", spoil([](Region& r) { r.names[1] = "\n\x01["; r.names[2] = ""; r.names[3] = "minecraft:snow[layers=99999999999999999999]"; })},
        {"60000 strange names", spoil([](Region& r) { while (r.names.size() < 60'000) { r.names.push_back("x:" + std::to_string(r.names.size())); } })},
    };
    for (const auto& [what, spoil_it] : ways) {
        if (geteuid() == 0 && std::string_view(what) == "no right to read") {
            continue;  // root may read everything
        }
        spoil_it(folder.path / file_of(0, 0));  // the region one stands in is asked for first
        CountingPainter painter;
        Errands errands(0);
        replica::RegionFolder world(folder.path, kColours);
        {
            WorldLoader loader(world, painter, errands, near_rules());
            run(loader, errands, 700);  // long enough to try again
            std::println("{}: {}", what, loader.state().problems.empty() ? "" : loader.state().problems[0]);
            CHECK(loader.state().problems.size() == 1);
            CHECK(painter.corners() == without);  // all that the others have is there
            folder.repair(0, 0);
            run(loader, errands, 700);
            CHECK(loader.state().problems.size() == 1);
            CHECK(painter.corners() == whole);
        }
        CHECK(painter.kept.empty());
    }
}

// Someone deletes or spoils the files while the player is in the middle of them: what is there stays, and is walked on.
void test_taken_away(const fs::path& place) {
    const Folder folder(place / "regions");
    CountingPainter painter;
    Errands errands(0);
    replica::RegionFolder world(folder.path, kColours);
    WorldLoader loader(world, painter, errands, near_rules());
    const Place far{-200, 20, 256};  // from here region 0, 0 is seen, but not in its finest detail
    run(loader, errands, 200, far);
    fs::remove(folder.path / file_of(0, 0));
    write_raw(folder.path / file_of(0, 1), Bytes(100, 1));
    std::vector<DrawItem> items;
    for (int x = -200; x < 256; x += 4) {
        const Place eye{static_cast<double>(x), 20, 256 + std::max(x, 0) * 0.98};  // towards region 0, 1 as well
        run(loader, errands, 3, eye);
        loader.choose(Camera::looking(eye, {eye.x + 50, 5, eye.z}, 90, 160, 90), items);
        const auto under = std::ranges::count_if(items, [&](const DrawItem& item) {
            const double width = 32.0 * static_cast<double>(item.cell);
            return item.corner.x <= eye.x + 20 && eye.x + 20 < item.corner.x + width && item.corner.z <= eye.z && eye.z < item.corner.z + width;
        });
        CHECK(under > 0);  // there is ground before the player's feet all the way
    }
    CHECK(loader.state().problems.size() == 2);
    folder.repair(0, 0);
    folder.repair(0, 1);
    run(loader, errands, 700);
    loader.choose(Camera::looking(kEye, {300, 5, 256}, 90, 160, 90), items);
    CHECK(loader.state().late == 0 && loader.state().problems.size() == 2);
}

// Files change while four threads read them, and someone walks there.
void test_exchanged(const fs::path& place) {
    const Folder folder(place / "regions");
    const std::size_t whole = corners_when_whole(folder);
    CountingPainter painter;
    Errands errands(4);
    replica::RegionFolder world(folder.path, kColours);
    LoadRules rules = near_rules();
    WorldLoader loader(world, painter, errands, rules);
    LoadedLand land;
    Dice dice;
    std::vector<DrawItem> items;
    const Stopwatch watch;
    int frame = 0;
    for (; watch.seconds() < 6; ++frame) {
        const int x = static_cast<int>(dice.next(3)) - 1, z = static_cast<int>(dice.next(3)) - 1;
        const fs::path path = folder.path / file_of(x, z);
        const Bytes& good = folder.good.at({x, z});
        switch (dice.next(7)) {
            case 0: write_raw(path, ByteView(good).first(dice.next(static_cast<std::uint32_t>(good.size())))); break;  // cut off, in place
            case 1: {
                Bytes wrong = good;
                wrong[dice.next(static_cast<std::uint32_t>(wrong.size()))] ^= 16;
                write_raw(path, wrong);
                break;
            }
            case 2: fs::remove(path); break;
            case 3: write_raw(path, folder.good.at({z, x})); break;
            default: folder.repair(x, z);
        }
        // To and fro, far enough that regions are let go and read again.
        const Place eye{256 + 1500 * std::sin(frame * 0.01), 20, 256};
        loader.update(eye, {30, 0, 0});
        land.update(loader);
        loader.choose(Camera::looking(eye, {eye.x + 50, 5, eye.z + 9}, 90, 160, 90), items);
        CHECK(loader.state().memory <= rules.memory);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    std::println("{} frames while files were exchanged, {} regions named", frame, loader.state().problems.size());
    CHECK(loader.state().problems.size() <= 9);
    for (const auto& [at, bytes] : folder.good) {
        folder.repair(at.first, at.second);
    }
    const auto stay = [&](Place eye, int at_least) {
        int quiet = 0;
        for (int i = 0; i < 40'000 && (i < at_least || quiet < 700); ++i) {
            loader.update(eye, {});
            quiet = loader.state().under_way == 0 ? quiet + 1 : 0;
            std::this_thread::sleep_for(std::chrono::microseconds(500));
        }
    };
    stay(kEye, 4500);  // also what was missing for a moment comes back
    // What is near stays in fine detail a little longer than it is needed, so how much is there depends on where the walk ended. Far away
    // and back again, only what this place needs is there, as in the world that nobody has walked in.
    stay({kEye.x + 9000, kEye.y, kEye.z}, 0);
    CHECK(painter.corners() < whole);
    stay(kEye, 0);
    std::println("{} corners when all files are good again, {} on their way, {} columns, detail {}", painter.corners(), loader.state().under_way, loader.state().columns, loader.state().detail);
    CHECK(loader.state().under_way == 0 && painter.corners() == whole);
}

// Errands ask for memory too, and may not get it. Each request is refused once: the loader says so, and tries again.
// Three runs share the rounds: this is every third, from `first` on. Each needs the one before them all, in which nothing is refused.
void test_refused_memory(const fs::path& place, std::size_t first) {
    const Folder folder(place / "regions", false);
    const std::size_t whole = corners_when_whole(folder);
    std::size_t named = 0;
    constexpr long kPlenty = 1'000'000'000;
    std::vector<long> rounds{kPlenty}, begins;  // in the first round nothing is refused, but it is noted where each errand begins
    begins.reserve(10'000);
    for (long refused = 0; refused < 40'000; refused = refused * 5 + 1) {
        rounds.push_back(refused);
    }
    std::size_t played = 0;
    for (std::size_t round = 0; round < rounds.size(); round += round == 0 ? first : 3) {
        const long refused = rounds[round];
        played += round == 0 ? 0 : 1;
        CountingPainter painter;
        Errands errands(0);
        replica::RegionFolder world(folder.path, kColours);
        WorldLoader loader(world, painter, errands, near_rules());
        heap::refuse_after = refused;
        const auto keep_count = [&] { return std::exchange(heap::refuse_after, -1); };
        long left = keep_count();
        for (int i = 0; i < 1000; ++i) {
            loader.update(kEye, {});
            heap::refuse_after = left;
            for (long before = left; errands.run_one(); before = heap::refuse_after) {
                if (round == 0 && before != heap::refuse_after) {
                    begins.push_back(kPlenty - before);
                }
            }
            left = keep_count();
        }
        if (round == 0) {
            // In the middle of errands of all kinds: nearly all requests are of the few that read files, nearly all errands make meshes.
            for (std::size_t part = 0; part < 16; ++part) {
                const std::size_t at = part * (begins.size() - 1) / 16;
                rounds.push_back((begins[at] + begins[at + 1]) / 2);
            }
        }
        named += loader.state().problems.size();
        std::println("refused after {}: {} corners, {} columns, {}", refused, painter.corners(), loader.state().columns, loader.state().problems.empty() ? "" : loader.state().problems[0]);
        CHECK(loader.state().problems.size() <= 1);
        CHECK(painter.corners() == whole);
    }
    std::println("{} errands ask for memory; {} of {} refusals were told, and there are {} in all", begins.size(), named, played, rounds.size() - 1);
    CHECK(named > 1);
}

// A mesh that did not get its memory must leave nothing behind for the next one: the mesher keeps what it works with.
void test_refused_mesh(const fs::path& place) {
    const Folder folder(place / "regions", false);
    replica::RegionFolder world(folder.path, kColours);
    const Region region = small_region(0, 0, kRegionEdge);
    const LookTable looks(world.looks_of(region.names));
    const auto by_kinds = [&](const PackedSection& a, const PackedSection& b) { return a.kinds().size() < b.kinds().size(); };
    const PackedSection& full = *std::ranges::max_element(region.sections, by_kinds);
    const auto plain = std::ranges::find_if(region.sections, [&](const PackedSection& section) { return !section.same_everywhere() && section.kinds().size() < full.kinds().size(); });
    CHECK(plain != region.sections.end());
    const auto mesh_of = [&](Mesher& mesher, const PackedSection& section) {
        static Cells cells;
        section.unpack(cells);
        return mesher.build(looks, cells, {});
    };
    const auto fresh = std::make_unique<Mesher>();
    const Mesh right = mesh_of(*fresh, *plain);
    CHECK(!right.empty());
    long refused = 0;
    for (bool refuses = true; refuses; ++refused) {
        const auto mesher = std::make_unique<Mesher>();  // its lists are still empty, so that each of them asks for memory
        heap::refuse_after = refused;
        refuses = false;
        try {
            mesh_of(*mesher, full);
        } catch (const std::bad_alloc&) {
            refuses = true;
        }
        heap::refuse_after = -1;
        CHECK(mesh_of(*mesher, *plain) == right);
    }
    std::println("a mesh asks {} times for memory", refused - 1);
    CHECK(refused > 10);
}

// Someone has built in a region, goes away, and its file is damaged. What was built must still be there when the file is good
// again, even after a new start in between, and until then nothing may be written over it.
void test_changed_region(const fs::path& place) {
    const Folder folder(place / "regions");
    const Int3 near{200, 20, 200}, beside{520, 20, 200};  // in regions 0, 0 and 1, 0
    const Place here{205, 20, 205}, away{205, 20, 205 - 3000};
    Errands errands(0);
    Jobs jobs(1);
    const auto name_at = [](WorldLoader& loader, LoadedLand& land, Int3 cell) {
        land.update(loader);
        const CellId id = CellReader(land.cells()).at(cell);
        return id == kUnknown ? std::string("unknown") : loader.names().name(id);
    };
    {
        WorldSave save(place / "save", kRegionEdge);
        CountingPainter painter;
        replica::RegionFolder world(folder.path, kColours);
        WorldLoader loader(world, painter, errands, near_rules(), &save);
        LoadedLand land;
        LandChanges changes(loader, land, jobs);
        run(loader, errands, 300, here);
        land.update(loader);
        const CellId glass = loader.names().number("minecraft:glass");
        CHECK(changes.change(Deed{{near, glass}}) > 0);
        changes.end_step();
        run(loader, errands, 900, here);

        // The file is damaged while the region is in memory: nothing happens to it.
        write_raw(folder.path / file_of(0, 0), Bytes(100, 1));
        run(loader, errands, 900, here);
        CHECK(name_at(loader, land, near) == "minecraft:glass" && loader.state().problems.empty());

        // Away and back: now there is no land, and nobody can build there. Next to it everything goes on.
        run(loader, errands, 300, away);
        run(loader, errands, 300, here);
        CHECK(loader.state().problems.size() == 1);
        CHECK(name_at(loader, land, near) == "unknown");
        CHECK(changes.change(Deed{{near, glass}}) == 0);
        run(loader, errands, 300, {515, 20, 205});
        land.update(loader);
        CHECK(changes.change(Deed{{beside, glass}}) > 0);
        changes.end_step();
        CHECK(save.save().empty());
    }
    // A new start with the damaged file, which saves once more. Then the file is good again, and all is there.
    WorldSave save(place / "save", kRegionEdge);
    CountingPainter painter;
    replica::RegionFolder world(folder.path, kColours);
    WorldLoader loader(world, painter, errands, near_rules(), &save);
    LoadedLand land;
    run(loader, errands, 300, here);
    CHECK(name_at(loader, land, near) == "unknown" && loader.state().problems.size() == 1);
    CHECK(save.save().empty());
    folder.repair(0, 0);
    run(loader, errands, 900, here);
    CHECK(name_at(loader, land, near) == "minecraft:glass");
    run(loader, errands, 300, {515, 20, 205});
    CHECK(name_at(loader, land, beside) == "minecraft:glass");
}

template <typename Work>
std::string said_on_stderr(const fs::path& file, Work work) {
    std::fflush(stderr);
    const int usual = dup(STDERR_FILENO), other = open(file.c_str(), O_CREAT | O_TRUNC | O_WRONLY | O_CLOEXEC, 0600);
    CHECK(usual >= 0 && other >= 0 && dup2(other, STDERR_FILENO) >= 0);
    work();
    std::fflush(stderr);
    CHECK(dup2(usual, STDERR_FILENO) >= 0);
    close(usual);
    close(other);
    const Bytes bytes = read_whole(file);
    return {bytes.begin(), bytes.end()};
}

void test_colours(const fs::path& place) {
    const Folder folder(place / "regions");
    const fs::path path = folder.path / "colours.txt";
    const Bytes good = read_whole(kColours);
    const std::vector<std::string> names{"minecraft:air", "minecraft:acacia_door[half=lower]", "minecraft:zombie_head"};
    const std::vector<Look> right = replica::Appearance(kColours).looks_of(names);
    const auto materials_of = [&](ByteView bytes) {
        write_raw(path, bytes);
        replica::Appearance appearance(path);
        CHECK(appearance.looks_of(names).size() == names.size());
        for (const Material& m : appearance.materials()) {
            CHECK(std::isfinite(m.red + m.green + m.blue) && m.red >= 0 && m.green >= 0 && m.blue >= 0 && m.red < 10 && m.green < 10 && m.blue < 10);
        }
        return std::vector<Material>(appearance.materials().begin(), appearance.materials().end());
    };
    const std::vector<Material> expected = materials_of(good);
    Dice dice;
    for (int i = 0; i < 20; ++i) {
        materials_of(ByteView(good).first(100 + dice.next(static_cast<std::uint32_t>(good.size() - 100))));
        Bytes wrong = good;
        for (int n = 0; n < 200; ++n) {
            wrong[dice.next(static_cast<std::uint32_t>(wrong.size()))] ^= static_cast<std::uint8_t>(1U << dice.next(8));
        }
        materials_of(wrong);
    }
    // One line that is no colour costs only itself, not all that come after it.
    Bytes with_line = good;
    const std::string_view strange = "stone_of_no_colour nan -5 1e30 blue\n\nand_one_more 1\n";
    with_line.insert(with_line.begin(), strange.begin(), strange.end());
    CHECK(materials_of(with_line) == expected);

    // Without the file, or without a colour in it, the world is there all the same, in one colour.
    std::size_t corners = 0;
    {
        CountingPainter painter;
        Errands errands(0);
        replica::RegionFolder world(folder.path, kColours);
        WorldLoader loader(world, painter, errands, near_rules());
        run(loader, errands, 200);
        corners = painter.corners();
    }
    for (const bool there : {false, true}) {
        fs::remove(path);
        if (there) {
            write_raw(path, Bytes(3000, 0));
        }
        CountingPainter painter;
        Errands errands(0);
        replica::RegionFolder world(folder.path, path);
        WorldLoader loader(world, painter, errands, near_rules());
        run(loader, errands, 200);
        CHECK(loader.state().problems.empty() && loader.state().regions >= 9 && painter.corners() > corners / 2);
        std::set<std::tuple<float, float, float>> colours;
        for (const Material& m : world.materials()) {
            colours.insert({m.red, m.green, m.blue});
        }
        CHECK(colours.size() <= 2);  // grey, and that of what is empty
    }
    // The land and the pictures of the row each read the colours for themselves, on threads of their own. The player is told once.
    const fs::path missing = folder.path / "no_colours.txt";
    const std::string said = said_on_stderr(place / "said.txt", [&] {
        Jobs jobs(4);
        jobs.for_each(8, [&](std::size_t) { CHECK(replica::Appearance(missing).looks_of(names).size() == names.size()); });
    });
    CHECK(said.contains(missing.string()) && std::ranges::count(said, '\n') == 1);
    // Nor does each say that some lines are damaged.
    const fs::path partly = folder.path / "partly.txt";
    Bytes damaged = good;
    for (const char c : std::string_view("this is no colour\nnor is this\n")) {
        damaged.push_back(static_cast<std::uint8_t>(c));
    }
    write_raw(partly, damaged);
    const std::string warned = said_on_stderr(place / "warned.txt", [&] {
        Jobs jobs(4);
        jobs.for_each(8, [&](std::size_t) { CHECK(replica::Appearance(partly).looks_of(names).size() == names.size()); });
    });
    CHECK(warned.contains("2 lines say no colour") && std::ranges::count(warned, '\n') == 1);
    // After the first look the file may go: what a block was once said to look like stays.
    write_raw(path, good);
    replica::RegionFolder world(folder.path, path);
    CHECK(world.looks_of(names).size() == names.size());
    fs::remove(path);
    const std::vector<std::string> more{"minecraft:air", "minecraft:acacia_door[half=lower]", "minecraft:zombie_head", "minecraft:acacia_button"};
    CHECK(world.looks_of(more).size() == more.size());
}

}  // namespace

// Without arguments all parts, one after another; with the name of a part only that one, so that ctest can run them side by
// side; `complete` and a list of names fails if the list lacks a part.
// The painter has no room for a while, because another program took it. Meanwhile there is less detail, but nothing is tried in
// every frame; afterwards everything comes back.
void test_full_painter(const fs::path& place) {
    const Folder folder(place / "regions", false);
    const std::size_t whole = corners_when_whole(folder);
    for (const std::size_t share : {0, 40, 80}) {  // of 100
        CountingPainter painter;
        painter.room = whole * share / 100;
        Errands errands(0);
        replica::RegionFolder world(folder.path, kColours);
        WorldLoader loader(world, painter, errands, near_rules());
        run(loader, errands, 3000);
        const int in_vain = run(loader, errands, 1800);  // half a minute in which nothing changes
        // A little more is tried every 600 frames, so three times, with 8 columns under way at most: 24. Twice that is allowed for
        // the detail that goes up and down with it.
        CHECK(in_vain <= 48);
        const std::size_t refused = painter.refused, columns = loader.state().columns;
        std::println("room for {} of 100: {} corners, detail {:.2f}, {} meshes refused, {} columns; {} errands in the last 1800 frames", share, painter.corners(), loader.state().detail, refused, columns, in_vain);
        CHECK(refused > 0 && refused < 200);
        CHECK(loader.state().problems.size() == 1);
        CHECK(painter.corners() <= painter.room);
        painter.room = std::numeric_limits<std::size_t>::max();
        int frames = 0;
        for (; frames < 40'000 && (painter.corners() != whole || loader.state().detail < 1); frames += 100) {
            run(loader, errands, 100);
        }
        std::println("everything is back {} frames after there is room again, detail {:.2f}", frames, loader.state().detail);
        CHECK(painter.corners() == whole && loader.state().detail >= 1);
        CHECK(frames <= 18'000);  // five minutes
    }
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    const std::vector<std::pair<std::string_view, void (*)(const fs::path&)>> parts{
        {"fuzz", test_fuzz}, {"one_bad_region", test_one_bad_region}, {"taken_away", test_taken_away}, {"changed_region", test_changed_region}, {"colours", test_colours}, {"exchanged", test_exchanged}, {"refused_memory_1", [](const fs::path& place) { test_refused_memory(place, 1); }}, {"refused_memory_2", [](const fs::path& place) { test_refused_memory(place, 2); }}, {"refused_memory_3", [](const fs::path& place) { test_refused_memory(place, 3); }}, {"refused_mesh", test_refused_mesh}, {"full_painter", test_full_painter}};
    const std::vector<std::string_view> wanted(argv + 1, argv + argc);
    if (!wanted.empty() && wanted[0] == "complete") {
        for (const auto& [name, part] : parts) {
            CHECK(std::ranges::contains(wanted, name));
        }
        CHECK(wanted.size() == parts.size() + 1);
        return 0;
    }
    const fs::path place = fs::temp_directory_path() / ("broken_files_test_" + std::to_string(getpid()));
    std::size_t done = 0;
    for (const auto& [name, part] : parts) {
        if (wanted.empty() || std::ranges::contains(wanted, name)) {
            fs::create_directories(place);
            const Stopwatch watch;
            part(place);
            std::println("{}: right, after {:.1f} s", name, watch.seconds());
            fs::remove_all(place);
            ++done;
        }
    }
    CHECK(done == (wanted.empty() ? parts.size() : wanted.size()));
}
