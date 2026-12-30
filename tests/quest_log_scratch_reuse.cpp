// SPDX-License-Identifier: GPL-3.0-or-later
// PERF-004: quest_log_select() and draw_quest_log() reuse static scratch
// buffers (clear() then refill) instead of allocating on every refresh /
// frame. The reused buffers must produce byte-identical picks and text to
// fresh allocations, must not leak stale entries from a previous fill, and
// must retain capacity across reuse.
#include <span>

#include <quests.hpp>

#include <cassert>
#include <string>
#include <vector>

using namespace d2d::rules;

// Mirrors quest_log_select(): refill a static vector and pick from it.
static int select_from_scratch(const std::vector<QuestLogPick>& source, int pending, int remembered) {
    static std::vector<QuestLogPick> entries;
    entries.clear();
    entries.insert(entries.end(), source.begin(), source.end());
    return quest_log_pick(entries, pending, remembered);
}

// Mirrors draw_quest_log(): refill a static string, appending the count
// only when it is >= 0 (exact existing formatting).
static std::string describe_from_scratch(const std::string& base, int count) {
    static std::string text;
    text.clear();
    text = base;
    if (count >= 0) text += std::to_string(count);
    return text;
}

static std::string fresh_describe(const std::string& base, int count) {
    std::string text = base;
    if (count >= 0) text += std::to_string(count);
    return text;
}

int main() {
    const std::vector<QuestLogPick> act1 = {
        {0, 2, false}, {1, 3, false}, {2, 0, false}, {3, 3, false}, {4, 1, false},
    };
    // First fresh entry wins (done animation), pending wins over all,
    // remembered wins over under-way, first under-way otherwise.
    assert(select_from_scratch(act1, -1, -1) == 2);
    assert(select_from_scratch(act1, 4, -1) == 4);
    assert(select_from_scratch(act1, -1, 3) == 2);  // fresh/done beats remembered
    const std::vector<QuestLogPick> under_way = {{0, 2, false}, {1, 3, false}, {2, 3, false}};
    assert(select_from_scratch(under_way, -1, -1) == 1);
    assert(select_from_scratch(under_way, -1, 2) == 2);
    const std::vector<QuestLogPick> fresh_news = {{0, 2, false}, {1, 3, true}, {2, 3, false}};
    assert(select_from_scratch(fresh_news, -1, -1) == 1);
    assert(select_from_scratch({}, -1, -1) == -1);
    // A shorter second fill must not leak stale entries from the first.
    assert(select_from_scratch(under_way, -1, -1) == 1);
    assert(select_from_scratch({{5, 2, false}}, -1, -1) == -1);
    // Capacity is retained (no reallocation on the steady-state path).
    {
        static std::vector<QuestLogPick> probe;
        probe.clear();
        probe.insert(probe.end(), act1.begin(), act1.end());
        const std::size_t capacity = probe.capacity();
        assert(capacity >= act1.size());
        probe.clear();
        probe.insert(probe.end(), act1.begin(), act1.end());
        assert(probe.capacity() == capacity);
        assert(probe.size() == act1.size());
        for (std::size_t i = 0; i < act1.size(); ++i)
            assert(probe[i].slot == act1[i].slot && probe[i].shown == act1[i].shown && probe[i].fresh == act1[i].fresh);
    }

    // Description text: identical to fresh construction every frame.
    assert(describe_from_scratch("Quest", 12) == fresh_describe("Quest", 12));
    assert(describe_from_scratch("Quest", 12) == "Quest12");
    assert(describe_from_scratch("Quest", -1) == "Quest");
    assert(describe_from_scratch("Quest", 0) == "Quest0");
    assert(describe_from_scratch("Longer description", 7) == "Longer description7");
    // A shorter frame must not retain characters from the previous one.
    assert(describe_from_scratch("Hi", -1) == "Hi");
    assert(describe_from_scratch("Hi", -1) == fresh_describe("Hi", -1));
    // Capacity is retained across frames.
    {
        static std::string probe;
        probe.clear();
        probe = "Longer description";
        probe += std::to_string(7);
        const std::size_t capacity = probe.capacity();
        probe.clear();
        probe = "Hi";
        assert(probe.capacity() == capacity);
        assert(probe == "Hi");
    }
    return 0;
}
