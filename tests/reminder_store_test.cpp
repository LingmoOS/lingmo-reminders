// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>

#include "reminderstore.h"

using Reminders::Smart;
using Reminders::Store;

TEST(ReminderStore, ASampleStartsWithTheNineLists)
{
    const Store store = Store::sample();
    ASSERT_EQ(size_t(9), store.lists().size());
    EXPECT_EQ("groceries", store.lists()[4].id);
    const Reminders::List* groceries = store.list("groceries");
    ASSERT_NE(nullptr, groceries);
    const auto& sections = groceries->sections;
    ASSERT_EQ(size_t(4), sections.size());
    EXPECT_EQ("Bakery", sections[0].name);
    EXPECT_EQ(size_t(4), sections[0].items.size());
    EXPECT_EQ(size_t(16), store.total(*groceries));
    EXPECT_EQ(16, store.open(*groceries));
    EXPECT_EQ(0, store.completed(*groceries));
}

TEST(ReminderStore, TheSmartCardsCountEveryList)
{
    const Store store = Store::sample();
    const Reminders::SmartCounts counts = store.counts();
    EXPECT_EQ(1, counts.today);
    EXPECT_EQ(15, counts.scheduled);
    EXPECT_EQ(101, counts.all);
    EXPECT_EQ(0, counts.flagged);
    EXPECT_EQ(0, counts.completed);
    EXPECT_EQ(2, counts.assigned);

    EXPECT_EQ(counts.all, int(store.entries(Smart::All).size()));
    EXPECT_EQ(counts.assigned, int(store.entries(Smart::Assigned).size()));
}

TEST(ReminderStore, TickingAReminderMovesItToCompletedAndBack)
{
    Store store = Store::sample();
    store.setDone("groceries", 0, 0, true);
    EXPECT_EQ(15, store.open(*store.list("groceries")));
    EXPECT_EQ(1, store.completed(*store.list("groceries")));
    EXPECT_EQ(1, store.counts().completed);

    store.setDone("groceries", 0, 0, false);
    EXPECT_EQ(16, store.open(*store.list("groceries")));
    EXPECT_EQ(0, store.counts().completed);
}

TEST(ReminderStore, ClearingFinishedRemindersLeavesTheRest)
{
    Store store = Store::sample();
    store.setDone("groceries", 0, 0, true);
    store.setDone("groceries", 1, 1, true);
    EXPECT_EQ(2, store.clearCompleted("groceries"));
    EXPECT_EQ(14, store.total(*store.list("groceries")));
    EXPECT_EQ(0, store.completed(*store.list("groceries")));
    EXPECT_EQ("Bread", store.list("groceries")->sections[0].items[0].title);
}

TEST(ReminderStore, AnAddedReminderLandsInItsSection)
{
    Store store = Store::sample();
    store.addItem("groceries", "Bakery", "Rye bread", "🍞");
    EXPECT_EQ(17, store.total(*store.list("groceries")));
    EXPECT_EQ("Rye bread", store.list("groceries")->sections[0].items.back().title);

    store.addItem("groceries", "Frozen", "Peas");
    EXPECT_EQ(size_t(5), store.list("groceries")->sections.size());
    EXPECT_EQ("Frozen", store.list("groceries")->sections.back().name);
}

TEST(ReminderStore, AStoreSurvivesTheRoundTripThroughJson)
{
    Store store = Store::sample();
    store.setDone("groceries", 2, 0, true);
    const std::string text = store.toJson();
    const Store read = Store::fromJson(text);
    ASSERT_EQ(store.lists().size(), read.lists().size());
    EXPECT_EQ(16, read.total(*read.list("groceries")));
    EXPECT_EQ(1, read.completed(*read.list("groceries")));
    EXPECT_EQ("Bananas", read.list("groceries")->sections[2].items[0].title);
    EXPECT_TRUE(read.list("groceries")->sections[2].items[0].done);
}

TEST(ReminderStore, ANewListStartsEmptyWithAnIdOfItsOwn)
{
    Store store = Store::sample();
    const std::string id = store.addList("Ideas");
    ASSERT_NE(nullptr, store.list(id));
    EXPECT_EQ("Ideas", store.list(id)->name);
    EXPECT_FALSE(store.list(id)->color.empty());
    EXPECT_FALSE(store.list(id)->icon.empty());
    EXPECT_EQ(size_t(10), store.lists().size());
    // No section until the first reminder makes one, named after the list.
    EXPECT_TRUE(store.list(id)->sections.empty());
    EXPECT_EQ(0, store.total(*store.list(id)));
    store.addItem(id, "Ideas", "Sketch the kitchen");
    ASSERT_EQ(size_t(1), store.list(id)->sections.size());
    EXPECT_EQ("Ideas", store.list(id)->sections[0].name);

    // A second list made in the same second must not take the same id.
    EXPECT_NE(id, store.addList("Ideas"));
}

TEST(ReminderStore, RenamingAListKeepsEverythingInIt)
{
    Store store = Store::sample();
    store.renameList("groceries", "Shopping");
    EXPECT_EQ("Shopping", store.list("groceries")->name);
    EXPECT_EQ(16, store.total(*store.list("groceries")));
    // An empty name is not a rename.
    store.renameList("groceries", "");
    EXPECT_EQ("Shopping", store.list("groceries")->name);
}

TEST(ReminderStore, RemovingAListTakesItsRemindersWithIt)
{
    Store store = Store::sample();
    const int before = store.counts().all;
    EXPECT_EQ(16, store.total(*store.list("groceries")));
    EXPECT_TRUE(store.removeList("groceries"));
    EXPECT_EQ(nullptr, store.list("groceries"));
    EXPECT_EQ(size_t(8), store.lists().size());
    EXPECT_EQ(before - 16, store.counts().all);
    // Removing what is not there reports it.
    EXPECT_FALSE(store.removeList("groceries"));
}

TEST(ReminderStore, FlaggingAndDatingAReminder)
{
    Store store = Store::sample();
    store.setFlagged("groceries", 0, 0, true);
    EXPECT_EQ(1, store.counts().flagged);
    ASSERT_EQ(size_t(1), store.entries(Smart::Flagged).size());
    EXPECT_EQ("Croissants", store.entries(Smart::Flagged)[0].item->title);

    store.setDue("groceries", 0, 0, Store::isoDay(0));
    EXPECT_EQ(2, store.counts().today);
    store.setDue("groceries", 0, 0, std::string());
    EXPECT_FALSE(store.entries(Smart::Today).empty());
    EXPECT_EQ(1, store.counts().today);
}

TEST(ReminderStore, AReminderMovesToAnotherListIntact)
{
    Store store = Store::sample();
    store.setFlagged("groceries", 0, 0, true);
    store.setDue("groceries", 0, 0, Store::isoDay(2));
    const int work = store.total(*store.list("work"));

    store.moveItem("groceries", 0, 0, "work");
    EXPECT_EQ(15, store.total(*store.list("groceries")));
    EXPECT_EQ(work + 1, store.total(*store.list("work")));
    const Reminders::Item& moved = store.list("work")->sections[0].items.back();
    EXPECT_EQ("Croissants", moved.title);
    EXPECT_TRUE(moved.flagged);
    EXPECT_EQ(Store::isoDay(2), moved.due);
}

TEST(ReminderStore, RemovingAReminderLeavesTheSection)
{
    Store store = Store::sample();
    store.removeItem("groceries", 0, 0);
    EXPECT_EQ(15, store.total(*store.list("groceries")));
    EXPECT_EQ(size_t(4), store.list("groceries")->sections.size());
    EXPECT_EQ("Bread", store.list("groceries")->sections[0].items[0].title);
    // Out of range does nothing at all.
    store.removeItem("groceries", 9, 9);
    EXPECT_EQ(15, store.total(*store.list("groceries")));
}

TEST(ReminderStore, ASectionIsAppendedOnce)
{
    Store store = Store::sample();
    store.addSection("groceries", "Frozen");
    EXPECT_EQ(size_t(5), store.list("groceries")->sections.size());
    store.addSection("groceries", "Frozen");
    EXPECT_EQ(size_t(5), store.list("groceries")->sections.size());
}

TEST(ReminderStore, BrokenJsonLeavesAnEmptyStore)
{
    const Store store = Store::fromJson("{not json");
    EXPECT_TRUE(store.lists().empty());
}
