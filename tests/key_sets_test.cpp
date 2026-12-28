/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_quick_keys/key_sets.h>

using namespace quick_keys;

namespace {

Key signal(std::size_t slot)
{
    return {Key::Kind::Signal, slot, {}};
}

Key macro(const char* name)
{
    return {Key::Kind::Macro, 0, name};
}

KeySets sample()
{
    KeySets keys;
    keys.sets    = {{signal(17), signal(0), macro("Movie")}, {Key{}, macro("s17"), signal(143)}};
    keys.current = 1;
    return keys;
}

void testText()
{
    const KeySets keys = sample();
    const KeySets read = parse(serialize(keys));
    CHECK(read.sets == keys.sets && read.current == 1);
    // Damaged: never without a set, and never out of the limits.
    for (const char* text : {"", "x", "3", "\n\n", "-1\ns17"}) {
        CHECK(parse(text).sets.size() == 1 && parse(text).current == 0);
    }
    const KeySets odd = parse("9\ns17\nsx\nm\ns99999\ns5 ");
    CHECK(odd.sets.size() == 2 && odd.current == 1);
    CHECK(odd.sets[0][0] == signal(17) && odd.sets[0][1] == Key{} && odd.sets[0][2] == Key{});
    CHECK(odd.sets[1][0] == Key{} && odd.sets[1][1] == Key{} && odd.sets[1][2] == Key{});
    std::string many = "0";
    for (int line = 0; line < 100; ++line) {
        many += "\ns1";
    }
    CHECK(parse(many).sets.size() == MaximumSets);
    // It has to fit in the memory of the settings.
    KeySets full;
    full.sets.assign(MaximumSets, {macro("Sixteen letters!"), macro("Sixteen letters!"), macro("Sixteen letters!")});
    CHECK(serialize(full).size() < 500);
}

void testChanges()
{
    KeySets keys = sample();
    CHECK(!forgetSignals(keys, {18, 20}));
    CHECK(forgetSignals(keys, {17, 143}));
    CHECK(keys.sets[0][0] == Key{} && keys.sets[0][1] == signal(0) && keys.sets[1][2] == Key{});
    // A macro with the name of a signal is still there.
    CHECK(keys.sets[1][1] == macro("s17"));
    CHECK(renameMacro(keys, "Movie", "Cinema") && keys.sets[0][2] == macro("Cinema"));
    CHECK(!renameMacro(keys, "Movie", "Other"));
    // The name given can be the one that is erased.
    CHECK(forgetMacro(keys, keys.sets[0][2].macro) && keys.sets[0][2] == Key{});

    keys = sample();
    removeSet(keys, 0);
    CHECK(keys.sets.size() == 1 && keys.current == 0 && keys.sets[0] == sample().sets[1]);
    removeSet(keys, 0);
    CHECK(keys.sets.size() == 1 && keys.sets[0] == KeySet{} && keys.current == 0);
    removeSet(keys, 5);
    CHECK(keys.sets.size() == 1);
}

}  // namespace

int main()
{
    testText();
    testChanges();
    return finish();
}
