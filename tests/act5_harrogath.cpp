// SPDX-License-Identifier: GPL-3.0-or-later
#include <character_store.hpp>
#include <gamedata_load.hpp>
#include <world.hpp>
#include <sys/resource.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <queue>
#include <stdexcept>
#include <string>

using namespace d2d::game;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("CHECK failed: ") + #x); } while (0)

static void open_doors(World& w) {
    for (std::size_t i = 0; i < w.level->npcs.size(); ++i)
        if (World::is_door(w.level->npcs[i].operate_fn)) {
            const auto found = w.doors.find({w.level, int(i)});
            if (found == w.doors.end() || found->second.mode == 0) w.operate_door(int(i), 1000);
        }
    w.reopen_doors();
}

struct Crossing { float x, y, gx, gy; };
static Crossing find_crossing(World& source, World& target) {
    const auto& from = *source.level;
    const auto& to = *target.level;
    const float dx = float(to.world_x - from.world_x), dy = float(to.world_y - from.world_y);
    Crowd empty;
    auto candidate = [&](float x, float y, float gx, float gy) {
        if (from.inside(gx, gy) || !to.inside(gx - dx, gy - dy)) return false;
        source.fight.rooms_up(from, x, y, true);
        target.fight.rooms_up(to, gx - dx, gy - dy, true);
        open_doors(source);
        open_doors(target);
        if (from.unit_blocked(x, y) || from.unit_blocked(gx, gy)) return false;
        const auto path = player_walk(from, x, y, gx, gy, false, empty, nullptr);
        return !path.empty() && !from.inside(path.back().first, path.back().second);
    };
    for (int axis = 0; axis < 2; ++axis)
        for (int sign : {-1, 1}) {
            const int span = axis ? from.ds1.width() : from.ds1.height();
            const float edge = sign < 0 ? 0.f : float(axis ? from.ds1.height() : from.ds1.width());
            for (int step = 0; step < span * 5; ++step) {
                const float along = (float(step) + 0.5f) / 5;
                const float a = edge - sign * 0.9f, b = edge + sign * 0.9f;
                const Crossing c = axis ? Crossing{along, a, along, b} : Crossing{a, along, b, along};
                if (candidate(c.x, c.y, c.gx, c.gy)) return c;
            }
        }
    throw std::runtime_error("no traversable walking seam between " + from.name + " and " + to.name);
}

static void check_town_portal(World& w, const Level* field, const Level* town, bool tome) {
    constexpr int item_id = 123456;
    constexpr unsigned cast_at = 13000;
    const auto [start_x, start_y] = field->nearest_free(float(field->ds1.width()) / 2, float(field->ds1.height()) / 2);
    w.arrive(field, start_x, start_y, "town portal test");
    d2d::d2s::Item item;
    item.id = item_id;
    item.code = tome ? "tbk" : "tsc";
    item.quantity = tome ? 2 : 0;
    w.character.items.push_back(item);

    w.fight.monsters.clear();
    w.tick({cmd::UseItem{item_id}}, cast_at, cast_at - 40);
    for (unsigned t = cast_at + 40; t < cast_at + 2400 && !w.portal[0].level; t += 40) {
        w.fight.monsters.clear();
        w.tick({}, t, t - 40);
    }
    CHECK(w.portal[0].level == field && w.portal[1].level == town);
    CHECK(town->inside(w.portal[1].x, w.portal[1].y));
    CHECK(!town->unit_blocked(w.portal[1].x, w.portal[1].y));
    const auto used = std::ranges::find(w.character.items, item_id, &d2d::d2s::Item::id);
    if (tome) {
        CHECK(used != w.character.items.end() && used->quantity == 1);
        w.character.items.erase(used);
    } else {
        CHECK(used == w.character.items.end());
    }

    w.tick({cmd::Interact{-2000}}, 15500, 15460);
    CHECK(w.level == town);
    w.tick({cmd::Interact{-2001}}, 15540, 15500);
    CHECK(w.level == field);
    CHECK(!w.portal[0].level && !w.portal[1].level);
}

int main(int argc, char** argv) try {
    if (argc < 2) { std::puts("SKIP: owner archives required"); return 0; }
    setenv("D2D_SERIAL_LOADING", "1", 1);
    unsetenv("D2D_PREFETCH");
    auto d = load_game_data(argv[1], std::filesystem::path(argv[1]) / "LODPatch_114d.exe", 3, false);
    CHECK(d);

    const auto tmp = std::filesystem::temp_directory_path() / "d2-act5-harrogath-test";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);
    std::filesystem::create_directories(tmp, ec);
    CHECK(d->item_tables.has_value());
    CharacterStore store{tmp, &*d->item_tables};

    for (unsigned seed : {3u, 7u, 12345u}) {
        if (argc > 2 && seed != 3u) continue;
        set_map_seed(*d, seed, 0, true);

        // 1. Start an expansion character in Chaos Sanctuary (108) with Terror's End completed and Tyrael's portal open.
        const Level* chaos = d->level(d2d::rules::level_ids::kChaosSanctuary);
        CHECK(chaos);
        World w(&*d, -1, -1);
        w.characters = &store;
        w.character.character_class = 4; // Barbarian
        w.character.header.name = "Act5Test";
        w.character.header.cls = 4;
        w.character.header.status = 0x20; // Expansion
        w.character.header.level = 30;
        w.character.header.difficulty[0] = 0x80 | 3; // Normal, Act IV
        w.character.stats.values[d2d::d2s::kLevel] = 30;
        w.character.stats.values[d2d::d2s::kLife] = w.character.stats.values[d2d::d2s::kMaxLife] = 256000;
        w.character.stats.values[d2d::d2s::kMana] = w.character.stats.values[d2d::d2s::kMaxMana] = 256000;
        w.character.stats.values[d2d::d2s::kStamina] = w.character.stats.values[d2d::d2s::kMaxStamina] = 256000;
        d2d::rules::quest::set(w.character.header.quests[0], d2d::rules::TerrorQuest::kQuest, 0);
        w.arrive(chaos, chaos->start.first, chaos->start.second, "test");

        // Spawn Tyrael's portal (kLastPortal = 566) beside the player in Chaos Sanctuary.
        const int portal_idx = int(chaos->npcs.size());
        auto* chaos_mut = const_cast<Level*>(chaos);
        d2d::game::Npc portal_obj;
        portal_obj.object_id = d2d::rules::object_ids::kLastPortal;
        portal_obj.operate_fn = d2d::rules::operate_fn::kLastPortal;
        portal_obj.x = w.player.x + 1.0f;
        portal_obj.y = w.player.y;
        chaos_mut->npcs.push_back(portal_obj);
        w.npc_states.push_back({portal_obj.x, portal_obj.y});

        // 2. Operate Tyrael's portal -> must arrive in Harrogath (109).
        CHECK(w.act4_operate(portal_idx, 1000));
        chaos_mut->npcs.pop_back();
        CHECK(w.level && w.level->id == d2d::rules::level_ids::kHarrogath);
        CHECK(w.act() == 4);
        CHECK(w.level->start.first >= 0 && w.level->start.second >= 0);
        CHECK(!w.level->unit_blocked(w.player.x, w.player.y));
        CHECK(!w.level->dt1s.empty());
        CHECK(d2d::rules::quest::bit(w.character.header.quests[0], 0x1c, 0));
        CHECK(d2d::rules::quest::bit(w.character.header.quests[0], 0x1c, 13));
        CHECK(w.character.header.waypoint(0, 30));
        CHECK(w.character.header.progression == 4); // Harrogath WP
        std::printf("PASS seed=%u Tyrael portal -> Harrogath (%dx%d, start=%.1f,%.1f, npcs=%zu, dt1s=%zu)\n",
                    seed, w.level->ds1.width(), w.level->ds1.height(), w.player.x, w.player.y,
                    w.level->npcs.size(), w.level->dt1s.size());

        // 3. Demand-load Bloody Foothills (110) by approaching Harrogath's west gate,
        //    walk out into Bloody Foothills, and walk back into Harrogath.
        const Level* harrogath = w.level;
        CHECK(!d->levels.contains(d2d::rules::level_ids::kBloodyFoothills));
        w.arrive(harrogath, 4.0f, 18.0f, "approach west gate");
        w.tick({cmd::Move{1.0f, 18.0f, false}}, 1040, 1000);
        CHECK(d->levels.contains(d2d::rules::level_ids::kBloodyFoothills));
        const Level* foothills = d->level(d2d::rules::level_ids::kBloodyFoothills);
        CHECK(foothills);
        CHECK(foothills->ds1.width() == 240 && foothills->ds1.height() == 48);
        CHECK(!foothills->dt1s.empty());

        World other(&*d, -1, -1);
        other.character.stats = w.character.stats;
        other.arrive(foothills, 232.f, 18.f, "test");
        const Crossing c = find_crossing(w, other);
        w.arrive(harrogath, c.x, c.y, "test gate");
        open_doors(w);
        w.fight.monsters.clear();
        for (unsigned t = 1080; t < 6080 && w.level == harrogath; t += 40) {
            w.fight.monsters.clear();
            w.tick({cmd::Move{c.gx, c.gy, false}}, t, t - 40);
        }
        CHECK(w.level == foothills);
        CHECK(w.act() == 4);
        CHECK(!foothills->unit_blocked(w.player.x, w.player.y));
        std::printf("PASS seed=%u walked Harrogath -> Bloody Foothills at (%.1f, %.1f)\n", seed, w.player.x, w.player.y);

        // Verify Bloody Foothills strip ordering, lower-wall presence, and full end-to-end
        // walkability from the Harrogath gate to the western barricade strip.
        {
            std::array<int, 15> strip_defs{};
            strip_defs.fill(-1);
            for (const auto& rm : foothills->rooms) {
                const int s = rm.x / 16;
                if (s >= 0 && s < 15) strip_defs[std::size_t(s)] = rm.def;
            }
            for (int i = 0; i < 15; ++i) CHECK(strip_defs[std::size_t(i)] == 879 - i);

            int lower_walls = 0;
            for (const auto& p : foothills->picks.values)
                if (p.layer == 0 && p.orient >= 16 && p.orient <= 19 && !p.hidden) ++lower_walls;
            CHECK(lower_walls > 0);

            const int bw = foothills->ds1.width(), bh = foothills->ds1.height();
            std::vector<std::uint8_t> vis(std::size_t(bw * bh), 0);
            std::queue<std::pair<int, int>> q;
            const int sx = std::clamp(int(w.player.x), 0, bw - 1), sy = std::clamp(int(w.player.y), 0, bh - 1);
            vis[std::size_t(sy * bw + sx)] = 1;
            q.push({sx, sy});
            int min_x = sx;
            while (!q.empty()) {
                auto [cx, cy] = q.front();
                q.pop();
                if (cx < min_x) min_x = cx;
                for (auto [dx, dy] : {std::pair{-1,0}, {1,0}, {0,-1}, {0,1}}) {
                    const int nx = cx + dx, ny = cy + dy;
                    if (nx < 0 || ny < 0 || nx >= bw || ny >= bh) continue;
                    auto& seen = vis[std::size_t(ny * bw + nx)];
                    if (seen) continue;
                    bool pass = false;
                    for (int sub = 0; sub < 5 && !pass; ++sub)
                        if (!foothills->unit_blocked(float(nx) + 0.1f + 0.2f * float(sub), float(ny) + 0.5f)) pass = true;
                    if (!pass) continue;
                    seen = 1;
                    q.push({nx, ny});
                }
            }
            CHECK(min_x < 16);
            std::printf("PASS seed=%u Bloody Foothills 15 strips sequential, lower_walls=%d, BFS min_x=%d\n",
                        seed, lower_walls, min_x);
        }

        // Verify stationary Act V constructs (Catapult / CatapultSpotter) never enter WL
        // and Catapult fires A1 cleanly when a foe is in range.
        {
            const auto cat_it = d->monsters.by_id.find("catapult2");
            const auto spot_it = d->monsters.by_id.find("catapultspotter2");
            CHECK(cat_it != d->monsters.by_id.end() && spot_it != d->monsters.by_id.end());
            d2d::rules::Rng ai_rng(seed + 99u);
            Monster cat = make_monster(*d, cat_it->second, 120.f, 22.f, ai_rng, 0);
            Monster spot = make_monster(*d, spot_it->second, 122.f, 22.f, ai_rng, 0);
            cat.next_act = 0;
            spot.next_act = 0;
            Foe dummy_foe;
            dummy_foe.x = 124.f;
            dummy_foe.y = 22.f;
            dummy_foe.alive = true;
            std::vector<Foe> foes{dummy_foe};
            std::vector<Monster> pack;
            std::vector<Missile> missiles;
            Crowd crowd;
            bool cat_attacked = false;
            for (std::uint32_t t = 40; t <= 4000; t += 40) {
                monster_update(*d, *foothills, cat, foes, ai_rng, t, 0.04f, crowd, missiles, pack);
                monster_update(*d, *foothills, spot, foes, ai_rng, t, 0.04f, crowd, missiles, pack);
                CHECK(cat.mode != "WL" && !cat.unit.walking);
                CHECK(spot.mode == "NU" && !spot.unit.walking);
                if (cat.mode == "A1") cat_attacked = true;
            }
            CHECK(cat_attacked);
            std::printf("PASS seed=%u Catapult / CatapultSpotter stationary AI & A1 fire\n", seed);
        }

        // Return to Harrogath across the same seam.
        const float back_x = c.x - float(foothills->world_x - harrogath->world_x);
        const float back_y = c.y - float(foothills->world_y - harrogath->world_y);
        open_doors(w);
        for (unsigned t = 6080; t < 11080 && w.level == foothills; t += 40) {
            w.fight.monsters.clear();
            w.tick({cmd::Move{back_x, back_y, false}}, t, t - 40);
        }
        CHECK(w.level == harrogath);
        std::printf("PASS seed=%u returned Bloody Foothills -> Harrogath at (%.1f, %.1f)\n", seed, w.player.x, w.player.y);

        using namespace d2d::rules::level_ids;
        World portal_world(&*d, -1, -1);
        portal_world.character = w.character;
        check_town_portal(portal_world, foothills, harrogath, false);
        const Level* passage = d->level(kCrystallinePassage);
        CHECK(passage);
        check_town_portal(portal_world, passage, harrogath, true);
        const Level* rocky_waste = d->level(kRockyWaste);
        const Level* lut_gholein = d->town_of(kRockyWaste);
        CHECK(rocky_waste && lut_gholein);
        check_town_portal(portal_world, rocky_waste, lut_gholein, false);
        std::printf("PASS seed=%u town portal round trips from the field, dungeon, and Act II\n", seed);

        // 4. Return travel to an earlier act via Harrogath's waypoint object and back to Harrogath.
        auto find_wp_npc = [](const Level& lvl) {
            for (std::size_t i = 0; i < lvl.npcs.size(); ++i)
                if (lvl.npcs[i].operate_fn == d2d::rules::operate_fn::kWaypoint) return int(i);
            return -1;
        };
        w.set_waypoint(0); // Rogue Encampment WP
        const int harro_wp = find_wp_npc(*harrogath);
        CHECK(harro_wp >= 0);
        w.tick({cmd::Waypoint{harro_wp, d2d::rules::level_ids::kRogueEncampment}}, 22000, 21960);
        CHECK(w.level && w.level->id == d2d::rules::level_ids::kRogueEncampment);
        CHECK(w.act() == 0);
        const int camp_wp = find_wp_npc(*w.level);
        CHECK(camp_wp >= 0);
        w.tick({cmd::Waypoint{camp_wp, d2d::rules::level_ids::kHarrogath}}, 33000, 32960);
        CHECK(w.level && w.level->id == d2d::rules::level_ids::kHarrogath);
        CHECK(w.act() == 4);
        CHECK(!w.level->unit_blocked(w.player.x, w.player.y));
        std::printf("PASS seed=%u waypoint return travel Harrogath -> Rogue Encampment -> Harrogath\n", seed);

        // Model a legacy LoD character with the Normal reward read and the
        // Nightmare scroll granted but still in the inventory.
        using namespace d2d::rules;
        CHECK(prison_of_ice_resistance(w.character.header.quests) == 0);
        const auto unearned = panel_stats(*d, w.character.header, w.character.items, w.character.stats).res;
        quest::set(w.character.header.quests[0], kPrisonOfIceQuest, 0);
        quest::set(w.character.header.quests[0], kPrisonOfIceQuest, kResistanceScrollRead);
        quest::set(w.character.header.quests[1], kPrisonOfIceQuest, kResistanceScrollGiven);
        CHECK(quest_text(w.character.header.quests[0], kPrisonOfIceQuest, {}).shown == 0);
        CHECK(prison_of_ice_resistance(w.character.header.quests) == 10);
        CHECK(!read_resistance_scroll(w.character.header.quests[2]));

        // Save the legacy flags and reload into a fresh World.

        const std::string err = store.save(w.character.header, w.character.stats, w.character.items);
        if (!err.empty()) throw std::runtime_error("save failed: " + err);
        std::vector<char> raw;
        {
            std::ifstream in(store.path("Act5Test"), std::ios::binary);
            CHECK(in.good());
            raw.assign(std::istreambuf_iterator<char>(in), {});
        }
        const auto bytes = std::as_bytes(std::span(raw));
        Character loaded;
        loaded.header = d2d::d2s::parse_header(bytes);
        loaded.stats = d2d::d2s::parse_stats(bytes, *d->item_tables);
        loaded.items = d2d::d2s::parse_items(bytes, *d->item_tables);
        loaded.character_class = loaded.header.cls;
        CHECK(loaded.header.active_act() == 4);
        CHECK(loaded.header.progression == 4);
        CHECK(loaded.header.waypoint(0, 30));
        CHECK(d2d::rules::quest::bit(loaded.header.quests[0], 0x1c, 0));

        World reloaded(&*d, -1, -1);
        reloaded.enter(loaded);
        CHECK(reloaded.level && reloaded.level->id == d2d::rules::level_ids::kHarrogath);
        CHECK(reloaded.act() == 4);
        CHECK(!reloaded.level->unit_blocked(reloaded.player.x, reloaded.player.y));
        CHECK(prison_of_ice_resistance(reloaded.character.header.quests) == 10);
        const auto inherited = panel_stats(*d, reloaded.character.header, reloaded.character.items, reloaded.character.stats).res;
        for (std::size_t i = 0; i < inherited.size(); ++i) CHECK(inherited[i] == unearned[i] + 10);
        CHECK(read_resistance_scroll(reloaded.character.header.quests[1]));
        CHECK(!read_resistance_scroll(reloaded.character.header.quests[1]));
        CHECK(prison_of_ice_resistance(reloaded.character.header.quests) == 20);
        for (int quest_id = kFirstAct5Quest; quest_id < kEveOfDestructionQuest; ++quest_id) {
            QuestBits flags{};
            quest::set(flags, quest_id, 1);
            CHECK(quest_text(flags, quest_id, {}).shown == 2);
            quest::set(flags, quest_id, 0);
            CHECK(quest_text(flags, quest_id, {}).shown == 0);
            quest::set(flags, quest_id, 12);
            CHECK(quest_text(flags, quest_id, {}).shown == 1);
        }
        // An imported physical scroll works through the item-use command.
        auto& current_quest = reloaded.character.header.quests[0];
        quest::set(current_quest, kPrisonOfIceQuest, kResistanceScrollRead, false);
        quest::set(current_quest, kPrisonOfIceQuest, kResistanceScrollGiven);
        reloaded.character.items.push_back({.code = "tr2", .id = 9999});
        reloaded.apply(cmd::UseItem{9999}, 34000);
        CHECK(!reloaded.carries("tr2"));
        CHECK(prison_of_ice_resistance(reloaded.character.header.quests) == 20);
        reloaded.character.items.push_back({.code = "tr2", .id = 9999});
        reloaded.apply(cmd::UseItem{9999}, 34100);
        CHECK(reloaded.carries("tr2"));
        CHECK(prison_of_ice_resistance(reloaded.character.header.quests) == 20);
        std::puts("PASS legacy quest flags, completed journal entries, and one-time resistance rewards");
        std::printf("PASS seed=%u save & reload -> Harrogath at (%.1f, %.1f)\n", seed, reloaded.player.x, reloaded.player.y);
    }

    std::filesystem::remove_all(tmp, ec);
    rusage ru{};
    getrusage(RUSAGE_SELF, &ru);
    std::printf("PASS: Act V first milestone (Tyrael portal -> Harrogath -> Bloody Foothills -> return -> save/reload), peak_rss_kib=%ld\n", ru.ru_maxrss);
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
