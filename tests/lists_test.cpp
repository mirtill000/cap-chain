/*
 * SPDX-FileCopyrightText: 2026 Capitano contributors
 *
 * SPDX-License-Identifier: MIT
 */
#include "check.h"

#include <apps/app_lists/list_data.h>
#include <apps/common/text_view/plain_text.h>
#include <apps/common/web/web_page.h>

using namespace lists;

namespace {

void testText()
{
    CHECK(common::plainText("caff\xC3\xA8 \xE2\x80\x9Cok\xE2\x80\x9D \xF0\x9F\x98\x80!", false) ==
          "caff\xC3\xA8 \"ok\" !");
    CHECK(common::plainText("a\nb\r\n", true) == "a\nb\n");
    CHECK(common::plainText("a\nb", false) == "a b");
    // Damaged UTF-8.
    CHECK(common::plainText("a\xC3", false) == "a");
    CHECK(common::plainText("\xE2\x82z\xFF\x80", false) == "z");
    CHECK(common::plainText("5 \xE2\x82\xAC", false) == "5 \xE2\x82\xAC");
    CHECK(common::shortened("caff\xC3\xA8", 5) == "caff");
    CHECK(common::shortened("caff\xC3\xA8", 6) == "caff\xC3\xA8");
    CHECK(common::foldedText("Caff\xC3\xA8 \xC3\x89") == "caffe e");
    CHECK(common::trimmed("  a b \n") == "a b");
    CHECK(common::trimmed(" \n").empty());
}

void testItems()
{
    std::vector<Item> items;
    CHECK(addItem(items, " Milk ") == Added::Yes);
    CHECK(addItem(items, "milk") == Added::Already);
    CHECK(addItem(items, "  ") == Added::Empty);
    CHECK(addItem(items, "Oat milk") == Added::Yes);
    CHECK(items.size() == 2 && openCount(items) == 2);
    // The exact name wins.
    CHECK(checkOff(items, "MILK") == &items[0]);
    CHECK(items[0].done && !items[1].done);
    CHECK(checkOff(items, "oat") == &items[1]);
    CHECK(checkOff(items, "bread") == nullptr);
    CHECK(checkOff(items, "") == nullptr);
    CHECK(addItem(items, "Milk") == Added::Yes);
    CHECK(!items[0].done && openCount(items) == 1);
    // Which one is not clear.
    addItem(items, "Brown bread");
    addItem(items, "White bread");
    CHECK(checkOff(items, "bread") == nullptr);
    sortItems(items);
    CHECK(items.back().text == "Oat milk");
    removeDone(items);
    CHECK(items.size() == 3);

    items.clear();
    for (std::size_t index = 0; index < MaximumItems; ++index) {
        CHECK(addItem(items, "item " + std::to_string(index)) == Added::Yes);
    }
    CHECK(addItem(items, "more") == Added::Full);
    items[3].done = true;
    CHECK(addItem(items, "more") == Added::Yes);
    CHECK(items.size() == MaximumItems && items[3].text == "item 4");
    CHECK(addItem(items, "item 5") == Added::Already);
}

void testSaved()
{
    Lists saved;
    addItem(saved.of(Kind::Shopping), "Caff\xC3\xA8");
    addItem(saved.of(Kind::Shopping), "1 bread");
    addItem(saved.of(Kind::ToDo), "Call N 0");
    checkOff(saved.of(Kind::Shopping), "1 bread");
    addNote(saved, "one\ntwo \\n three");
    addNote(saved, "newest");
    CHECK(saved.notes.front() == "newest");
    CHECK(addNote(saved, "newest") == Added::Already);
    CHECK(noteTitle(saved.notes.back()) == "one");
    CHECK(parse(serialize(saved)) == saved);
    CHECK(parse("") == Lists{});
    CHECK(parse("S 2 x\nS 0\nX 0 y\nS 0 \n\nT 0 ok") == parse("T 0 ok\n"));
    CHECK(parse("T 0 ok").of(Kind::ToDo).size() == 1);

    // Everything full stays within the size of the file.
    Lists full;
    for (std::size_t index = 0; index < MaximumItems; ++index) {
        for (auto& items : full.items) {
            CHECK(addItem(items, std::to_string(index) + std::string(100, 'x')) == Added::Yes);
        }
    }
    for (std::size_t index = 0; index < MaximumNotes; ++index) {
        CHECK(addNote(full, std::to_string(index) + std::string(1000, '\\')) == Added::Yes);
    }
    CHECK(addNote(full, "more") == Added::Full);
    CHECK(serialize(full).size() <= MaximumSavedSize);
}

void testForm()
{
    std::string value;
    CHECK(common::findFormField("a=1&bb=x%20y+z%C3%A8&c=", "bb", value) && value == "x y z\xC3\xA8");
    CHECK(common::findFormField("a=1&c=", "c", value) && value.empty());
    CHECK(!common::findFormField("a=1&bb", "b", value));
    CHECK(common::findFormField("a=%4", "a", value) && value == "%4");

    Lists lists;
    addItem(lists.of(Kind::Shopping), "Milk");
    addItem(lists.of(Kind::Shopping), "Eggs");
    checkOff(lists.of(Kind::Shopping), "Milk");
    CHECK(applyForm("shopping=Bread%0D%0AMilk%0D%0A%0D%0A&todo=&notes=a%0D%0Ab%0D%0A---%0D%0Ac", lists));
    CHECK((lists.of(Kind::Shopping) == std::vector<Item>{{"Bread", false}, {"Milk", true}}));
    CHECK(lists.of(Kind::ToDo).empty());
    CHECK((lists.notes == std::vector<std::string>{"a\nb", "c"}));
    const Lists before = lists;
    CHECK(!applyForm("shopping=a&todo=b", lists));
    std::string many = "todo=&notes=&shopping=";
    for (int index = 0; index < 41; ++index) {
        many += std::to_string(index) + "%0A";
    }
    CHECK(!applyForm(many, lists));
    CHECK(lists == before);
    addItem(lists.of(Kind::ToDo), "<b>&\"");
    CHECK(formPage(lists).find("&lt;b&gt;&amp;&quot;") != std::string::npos);
}

}  // namespace

int main()
{
    testText();
    testItems();
    testSaved();
    testForm();
    return finish();
}
