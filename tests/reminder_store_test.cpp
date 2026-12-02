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

TEST(ReminderStore, BrokenJsonLeavesAnEmptyStore)
{
    const Store store = Store::fromJson("{not json");
    EXPECT_TRUE(store.lists().empty());
}
