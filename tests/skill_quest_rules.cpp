// SPDX-License-Identifier: GPL-3.0-or-later
#include <character_store.hpp>
#include <gamedata_load.hpp>
#include <world.hpp>

#include <sys/resource.h>
#include <unistd.h>

#include <algorithm>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <stdexcept>
#include <string>

using namespace d2d::game;
using namespace d2d::d2s;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("skill_quest_rules line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static Level open_level(int id = 2) {
    Level area;
    area.id = id;
    area.ds1 = d2d::ds1::Map(48, 48, 0, 1);
    area.walk.assign(240 * 240, 0);
    return area;
}

static Character hero(const GameData& d, int cls, std::initializer_list<const char*> skills) {
    d2d::rules::Rng rng{ 11 };
    auto made = new_character(d, cls, "Rules", false, true, rng);
    Character c;
    c.name = made.header.name; c.header = made.header; c.character_class = cls;
    c.stats = made.stats; c.items = made.items;
    c.stats.values[kLevel] = 40;
    c.stats.values[kLife] = c.stats.values[kMaxLife] = 900 * 256;
    c.stats.values[kMana] = c.stats.values[kMaxMana] = 900 * 256;
    const auto& ids = d.skills.class_ids[std::size_t(cls)];
    for (const char* name : skills)
        for (std::size_t i = 0; i < ids.size() && i < c.stats.skills.size(); ++i)
            if (ids[i] == d.skills.by_name.at(name)) c.stats.skills[i] = 20;
    return c;
}

struct Scene {
    Level area;
    World w;
    std::uint32_t now = 1000;
    Scene(GameData& d, Character c, Level level = open_level()) : area(std::move(level)), w(&d, -1, -1) {
        w.character = std::move(c);
        w.arrive(&area, 20.f, 20.f, "rules");
        w.fight.update_fighters(now);
        w.fight.mon_level = &area;
        w.fight.monsters.clear();
    }
    void foe(const GameData& d, float x, float y, int id) {
        d2d::rules::Rng rng{ std::uint32_t(id) };
        auto monster = make_monster(d, d.monsters.row("zombie1"), x, y, rng, 0);
        monster.id = id; monster.hit_points = monster.stats.hit_points = 100000 * 256; monster.stats.armor_class = 0;
        w.fight.monsters.push_back(std::move(monster));
    }
    void run(int ticks, std::vector<Command> first = {}, const std::function<void()>& each = {}) {
        for (int i = 0; i < ticks; ++i, now += 40) { w.tick(i ? std::vector<Command>{} : first, now, now - 40); if (each) each(); }
    }
    int missiles(std::string_view name) const {
        return int(std::ranges::count_if(w.fight.missiles, [&](const Missile& missile) { return missile.info && missile.info->name == name; }));
    }
};

int main(int argc, char** argv) try {
    if (argc < 2) return 1;
    setenv("D2D_SERIAL_LOADING", "1", 1);
    auto data = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(data);
    auto& d = *data;
    int failed = 0;
    const auto test = [&](const char* name, const std::function<void()>& body) {
        try { body(); std::printf("PASS %s\n", name); }
        catch (const std::exception& error) { ++failed; std::printf("FAIL %s: %s\n", name, error.what()); }
    };
    const auto skill = [&](const char* name) { return d.skills.by_name.at(name); };

    // The pad aims every skill at the monster in reach.
    test("traps and hydras are cast at a targeted monster", [&] {
        Scene trap(d, hero(d, kAssassin, { "Charged Bolt Sentry" }));
        trap.foe(d, 23.f, 20.f, 900);
        std::size_t traps = 0;   // it goes once its shots are spent
        trap.run(50, { cmd::UseSkill{ skill("Charged Bolt Sentry"), 23.f, 20.f, 900, false } }, [&] { traps = std::max(traps, trap.w.fight.pets.size()); });
        CHECK(traps == 1);
        Scene hydra(d, hero(d, kSorceress, { "Hydra" }));
        hydra.foe(d, 23.f, 20.f, 900);
        hydra.run(50, { cmd::UseSkill{ skill("Hydra"), 23.f, 20.f, 900, false } });
        CHECK(hydra.w.fight.pets.size() == 3);
    });
    test("a shape shift cast again shifts back", [&] {
        Scene s(d, hero(d, kDruid, { "Wearwolf" }));
        const auto shifted = [&] { return std::ranges::any_of(s.w.fight.self_states, [&](const auto& state) { return state.skill == skill("Wearwolf"); }); };
        s.run(60, { cmd::UseSkill{ skill("Wearwolf"), 20.f, 20.f, -1, false } }); CHECK(shifted());
        s.run(60, { cmd::UseSkill{ skill("Wearwolf"), 20.f, 20.f, -1, false } }); CHECK(!shifted());
    });
    test("a refused Teleport costs no mana", [&] {
        Level walled = open_level();
        walled.teleport = 2;   // only in a clear line
        for (int y = 0; y < 240; ++y) for (int x = 110; x < 115; ++x) walled.walk[std::size_t(y) * 240 + std::size_t(x)] = 0xffff;
        Scene s(d, hero(d, kSorceress, { "Teleport" }), std::move(walled));
        s.w.character.stats.values[kMana] = s.w.character.stats.values[kMaxMana] = 40 * 256;   // too little to regain the cost meanwhile
        const auto before = s.w.character.stats.values[kMana];
        s.run(40, { cmd::UseSkill{ skill("Teleport"), 27.f, 20.f, -1, false } });
        CHECK(s.w.player.x < 21.f); CHECK(s.w.character.stats.values[kMana] == before);
        Scene clear(d, hero(d, kSorceress, { "Teleport" }));
        clear.w.character.stats.values[kMana] = clear.w.character.stats.values[kMaxMana] = 40 * 256;
        clear.run(15, { cmd::UseSkill{ skill("Teleport"), 27.f, 20.f, -1, false } });
        CHECK(clear.w.player.x > 26.f); CHECK(clear.w.character.stats.values[kMana] < before);
    });
    test("Mind Blast can convert", [&] {
        Scene s(d, hero(d, kAssassin, { "Mind Blast" }));
        for (int i = 0; i < 6; ++i) s.foe(d, 24.f + float(i % 3) * 0.6f, 19.6f + float(i / 3) * 0.8f, 900 + i);
        bool turned = false;
        for (int cast = 0; cast < 12 && !turned; ++cast)
            s.run(40, { cmd::UseSkill{ skill("Mind Blast"), 24.5f, 20.f, -1, false } },
                  [&] { turned = turned || std::ranges::any_of(s.w.fight.monsters, [](const Monster& monster) { return monster.align == 2; }); });
        CHECK(turned);
    });
    test("Plague Javelin leaves a ring of clouds", [&] {
        Scene s(d, hero(d, kAmazon, { "Plague Javelin" }));
        s.foe(d, 22.5f, 20.f, 900);   // in its range
        int most = 0;
        for (int cast = 0; cast < 6; ++cast)   // it can miss
            s.run(60, { cmd::UseSkill{ skill("Plague Javelin"), 22.5f, 20.f, 900, false } }, [&] { most = std::max(most, s.missiles("plaguejavcloud")); });
        std::printf("  clouds: %d\n", most); CHECK(most >= 8);
        Scene empty(d, hero(d, kAmazon, { "Plague Javelin" }));   // nobody struck: where its range runs out
        most = 0;
        empty.run(60, { cmd::UseSkill{ skill("Plague Javelin"), 24.f, 20.f, -1, false } }, [&] { most = std::max(most, empty.missiles("plaguejavcloud")); });
        CHECK(most == 23);
    });
    test("a thrown gas potion leaves its ring", [&] {
        Scene s(d, hero(d, kPaladin, {}));
        s.foe(d, 22.f, 20.f, 900);
        std::erase_if(s.w.character.items, [](const Item& item) { return item.location == item_location::kEquipped && (item.slot == 4 || item.slot == 5); });
        Item potion; potion.code = "gpl"; potion.id = 7777; potion.location = item_location::kEquipped; potion.slot = 4; potion.quantity = 5;
        s.w.character.items.push_back(potion);
        int most = 0;
        s.run(60, { cmd::UseSkill{ skill("Throw"), 22.f, 20.f, 900, false } }, [&] { most = std::max(most, s.missiles(d.missiles.at(d.thrown.at("gpl")).hit_sub)); });
        std::printf("  gas clouds: %d\n", most); CHECK(most >= 8);
    });
    test("Lightning Fury's bolt at the unit it struck", [&] {
        Scene s(d, hero(d, kAmazon, { "Lightning Fury" }));
        s.foe(d, 24.f, 20.f, 900);
        int most = 0;
        for (int cast = 0; cast < 6; ++cast)
            s.run(50, { cmd::UseSkill{ skill("Lightning Fury"), 24.f, 20.f, 900, false } }, [&] { most = std::max(most, s.missiles("furylightning")); });
        CHECK(most == 1);
    });
    test("Redemption takes every corpse in reach", [&] {
        Scene s(d, hero(d, kPaladin, { "Redemption" }));
        for (int i = 0; i < 8; ++i) {
            s.foe(d, 21.f + float(i % 4) * 0.5f, 20.5f + float(i / 4), 900 + i);
            auto& corpse = s.w.fight.monsters.back(); corpse.hit_points = 0; corpse.mode = "DD";
        }
        s.w.apply(cmd::SelectSkill{ skill("Redemption"), false }, s.now);
        int used = 0, at_once = 0;
        s.run(150, {}, [&] {
            const int now_used = int(std::ranges::count_if(s.w.fight.monsters, &Monster::corpse_used));
            at_once = std::max(at_once, now_used - used); used = now_used;
        });
        std::printf("  corpses taken: %d, most in one pulse: %d\n", used, at_once); CHECK(at_once > 1);
    });
    test("the Den of Evil is not cleared while rooms are still to come up", [&] {
        const Level* den = d.level(d2d::rules::DenQuest::kDen); CHECK(den);
        World w(&d, -1, -1); w.character = hero(d, kPaladin, {});
        const auto& way = den->warps.at(0);
        w.arrive(den, way.x, way.y, "den");
        std::uint32_t now = 1000;
        const auto tick = [&] { w.character.stats.values[kLife] = 900 * 256; w.tick({}, now, now - 40); now += 40; };
        for (int i = 0; i < 5; ++i) tick();
        CHECK(w.fight.mon_level == den);
        const std::size_t first = w.fight.monsters.size();
        for (auto& monster : w.fight.monsters) { monster.hit_points = 0; monster.mode = "DD"; }
        for (int i = 0; i < 5; ++i) tick();
        std::printf("  %zu monsters in the first rooms, den state %d\n", first, w.den.state); CHECK(first > 0); CHECK(w.den.state < 4);
    });
    test("Harrogath's gate opens, and shuts 500 ms later at the earliest", [&] {
        Level town = open_level(109);
        Npc gate; gate.operate_fn = 61; gate.mode = "NU"; gate.x = 24.f; gate.y = 20.f; town.npcs.push_back(gate);
        Scene s(d, hero(d, kPaladin, {}), std::move(town));
        CHECK(World::is_door(61));
        s.w.operate_door(0, 5000); CHECK((s.w.doors.at({ s.w.level, 0 }).mode) == 1);
        s.w.operate_door(0, 5200); CHECK((s.w.doors.at({ s.w.level, 0 }).mode) == 1);
    });
    test("the quest log shows the quests of Acts III and IV", [&] {
        using namespace d2d::rules;
        for (const int id : { 17, 18, 19, 20, 21, 22, 25, 26, 27 }) {
            QuestBits done{}; quest::set(done, id, 0);
            CHECK(quest_text(done, id, {}).shown == 0); CHECK(quest_text(done, id, {}).state == 11);
            QuestState begun; begun.log[std::size_t(id)] = 1;
            CHECK(quest_text({}, id, begun).string > 0); CHECK(quest_text({}, id, begun).shown == 3);
            CHECK(quest_text({}, id, {}).shown == 2);
        }
        for (const int id : { 7, 8, 15, 16, 23, 24, 28 }) CHECK(quest_text({}, id, {}).shown == 2);
    });
    test("a save that can't be written whole keeps the old one", [&] {
        const auto dir = std::filesystem::temp_directory_path() / ("d2-rules-" + std::to_string(getpid()));
        std::filesystem::create_directories(dir);
        CharacterStore store; store.dir = dir; store.tables = &*d.item_tables;
        auto c = hero(d, kPaladin, {});
        const auto read = [&] { std::ifstream in(store.path(c.header.name), std::ios::binary); return std::string(std::istreambuf_iterator<char>(in), {}); };
        const auto first = store.save(c.header, c.stats, c.items); const auto good = read();
        c.stats.values[kGold] = 77;
        std::signal(SIGXFSZ, SIG_IGN);
        rlimit old{}; getrlimit(RLIMIT_FSIZE, &old); rlimit small = old; small.rlim_cur = 100; setrlimit(RLIMIT_FSIZE, &small);   // a full card
        const auto second = store.save(c.header, c.stats, c.items);
        setrlimit(RLIMIT_FSIZE, &old); const auto after = read(); std::filesystem::remove_all(dir);
        CHECK(first.empty()); CHECK(good.size() > 100); CHECK(!second.empty()); CHECK(after == good);
    });
    return failed != 0;
} catch (const std::exception& error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
