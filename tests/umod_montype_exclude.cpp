// SPDX-License-Identifier: GPL-3.0-or-later
#include <uniques.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

using namespace d2d::rules;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string("umod_montype_exclude line ") + std::to_string(__LINE__) + ": " #x); } while (0)

static UMod mod(int id, const std::string& exclude1 = "", const std::string& exclude2 = "") {
    UMod m; m.id = id; m.enabled = true; m.exclude1 = exclude1; m.exclude2 = exclude2; return m;
}

int main() {
    // l_undead subtype whose parent chain is l_undead -> undead (MonType.txt).
    MonType undead_child;
    undead_child.montype = "l_undead";
    undead_child.montype_parents = { "undead" };

    // Direct exclusion still rejects.
    CHECK(!unique_detail::can_take(mod(1, "l_undead"), undead_child));
    // Parent exclusion rejects (the MON-001 fix).
    CHECK(!unique_detail::can_take(mod(2, "undead"), undead_child));
    CHECK(!unique_detail::can_take(mod(3, "", "undead"), undead_child));
    // Unrelated exclusion and no exclusion allow.
    CHECK(unique_detail::can_take(mod(4, "demon"), undead_child));
    CHECK(unique_detail::can_take(mod(5), undead_child));

    // Grandparent via a two-level chain (e.g. flyer -> demon via parent).
    MonType flyer;
    flyer.montype = "flyer";
    flyer.montype_parents = { "demon", "undead" };
    CHECK(!unique_detail::can_take(mod(6, "demon"), flyer));
    CHECK(!unique_detail::can_take(mod(7, "undead"), flyer));
    CHECK(unique_detail::can_take(mod(8, "l_undead"), flyer));

    // No parents loaded: only the literal type is excluded (fallback).
    MonType bare;
    bare.montype = "undead";
    CHECK(!unique_detail::can_take(mod(9, "undead"), bare));
    CHECK(unique_detail::can_take(mod(10, "demon"), bare));

    // Disabled and melee/fPick guards unchanged.
    UMod disabled = mod(11); disabled.enabled = false;
    CHECK(!unique_detail::can_take(disabled, bare));
    MonType melee; melee.montype = "human"; melee.melee = true;
    UMod multi = mod(12); multi.fpick = 2;
    CHECK(!unique_detail::can_take(multi, melee));
    std::puts("PASS: MonType parent exclusions reject, direct/unrelated allow");
    return 0;
}
