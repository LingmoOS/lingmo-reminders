// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "reminderstore.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "base/i18n.h"
#include "base/json.h"

namespace Reminders {
namespace {

using base::json::Value;
using Lingmo::I18n::tr;

std::string isoTomorrow(int daysAhead)
{
    const std::time_t now = std::time(nullptr);
    std::tm day{};
    localtime_r(&now, &day);
    day.tm_mday += daysAhead;
    day.tm_hour = 12;
    std::mktime(&day);
    char buffer[16];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", &day);
    return buffer;
}

std::string today() { return isoTomorrow(0); }

bool allDigits(const std::string& text)
{
    for (char c : text)
        if (c < '0' || c > '9')
            return false;
    return !text.empty();
}

// A date at noon, so a clock change around midnight cannot land on the day
// before or after. False when the text is not "YYYY-MM-DD".
bool parseIso(const std::string& iso, std::tm& out)
{
    if (iso.size() != 10 || iso[4] != '-' || iso[7] != '-')
        return false;
    if (!allDigits(iso.substr(0, 4)) || !allDigits(iso.substr(5, 2))
        || !allDigits(iso.substr(8, 2)))
        return false;
    std::tm value{};
    value.tm_year = std::stoi(iso.substr(0, 4)) - 1900;
    value.tm_mon = std::stoi(iso.substr(5, 2)) - 1;
    value.tm_mday = std::stoi(iso.substr(8, 2));
    if (value.tm_mon < 0 || value.tm_mon > 11 || value.tm_mday < 1 || value.tm_mday > 31)
        return false;
    value.tm_hour = 12;
    value.tm_isdst = -1;
    // mktime normalises a day the month does not have, as 31 February: the
    // date has to come back as it went in.
    std::tm check = value;
    if (std::mktime(&check) == std::time_t(-1))
        return false;
    if (check.tm_year != value.tm_year || check.tm_mon != value.tm_mon
        || check.tm_mday != value.tm_mday)
        return false;
    out = check;
    return true;
}

std::string isoFrom(std::tm day)
{
    day.tm_hour = 12;
    day.tm_isdst = -1;
    if (std::mktime(&day) == std::time_t(-1))
        return {};
    char buffer[16];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d", &day);
    return buffer;
}

std::string isoOf(int year, int month, int day)
{
    std::tm value{};
    value.tm_year = year - 1900;
    value.tm_mon = month - 1;
    value.tm_mday = day;
    return isoFrom(value);
}

bool isLeap(int year) { return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0; }

int daysInMonth(int year, int month)
{
    static const int kDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12)
        return 30;
    if (month == 2 && isLeap(year))
        return 29;
    return kDays[month - 1];
}

// 1 for Monday to 7 for Sunday, as the locale names the days.
int weekDay(const std::string& iso)
{
    std::tm day{};
    if (!parseIso(iso, day))
        return 0;
    // tm_wday counts from Sunday.
    return (day.tm_wday + 6) % 7 + 1;
}

List listWith(std::string id, std::string name, std::string color, std::string icon,
              std::vector<Section> sections)
{
    List list;
    list.id = std::move(id);
    list.name = std::move(name);
    list.color = std::move(color);
    list.icon = std::move(icon);
    list.sections = std::move(sections);
    return list;
}

} // namespace

Repeat repeatOf(const std::string& token)
{
    if (token == "daily")
        return Repeat::Daily;
    if (token == "weekdays")
        return Repeat::Weekdays;
    if (token == "weekly")
        return Repeat::Weekly;
    if (token == "monthly")
        return Repeat::Monthly;
    if (token == "yearly")
        return Repeat::Yearly;
    return Repeat::Never;
}

const char* repeatToken(Repeat repeat)
{
    switch (repeat) {
    case Repeat::Daily:
        return "daily";
    case Repeat::Weekdays:
        return "weekdays";
    case Repeat::Weekly:
        return "weekly";
    case Repeat::Monthly:
        return "monthly";
    case Repeat::Yearly:
        return "yearly";
    case Repeat::Never:
        break;
    }
    return "";
}

int SmartCounts::of(Smart smart) const
{
    switch (smart) {
    case Smart::Today:
        return today;
    case Smart::Scheduled:
        return scheduled;
    case Smart::All:
        return all;
    case Smart::Flagged:
        return flagged;
    case Smart::Completed:
        return completed;
    case Smart::Assigned:
        return assigned;
    }
    return 0;
}

Store Store::sample()
{
    Store store;
    store.m_persistent = false;

    const std::string soon = isoTomorrow(3);
    const std::string later = isoTomorrow(6);

    store.m_lists.push_back(listWith("reminders", tr("Reminders"), "#2F8BF5", "list",
        {{tr("Reminders"),
          {
              {.title = tr("Water the plants"), .emoji = "🌱", .due = today(), .repeat = Repeat::Daily},
              {.title = tr("Call the dentist"), .emoji = "☎️"},
              {.title = tr("Renew the passport"), .emoji = "🛂", .due = soon},
              {.title = tr("Book the train tickets"), .emoji = "🚆", .due = today()},
              {.title = tr("Read the camera manual"), .emoji = "📘"},
              {.title = tr("Back up the laptop"), .emoji = "💾"},
              {.title = tr("Pay the deposit"), .emoji = "💳", .due = later, .repeat = Repeat::Monthly},
              {.title = tr("Order new glasses"), .emoji = "👓"},
              {.title = tr("Write the week summary"), .emoji = "✍️"},
              {.title = tr("Sort the holiday photos"), .emoji = "🖼️"},
          }}}));

    store.m_lists.push_back(listWith("family", tr("Family"), "#F2557F", "heart",
        {{tr("Family"),
          {
              {.title = tr("Sunday lunch"), .emoji = "🍲"},
              {.title = tr("Grandma's birthday"), .emoji = "🎂", .due = soon},
              {.title = tr("Fix the bike"), .emoji = "🚲", .due = later},
              {.title = tr("Movie night"), .emoji = "🎬"},
              {.title = tr("Sign the school form"), .emoji = "📄"},
              {.title = tr("Wash the winter coats"), .emoji = "🧥"},
              {.title = tr("Visit uncle Wei"), .emoji = "🚗"},
          }}}));

    store.m_lists.push_back(listWith("work", tr("Work"), "#2F8BF5", "star",
        {{tr("Work"),
          {
              {.title = tr("Sprint review"), .emoji = "📊", .due = soon},
              {.title = tr("Reply to Ana"), .emoji = "✉️"},
              {.title = tr("Update the roadmap"), .emoji = "🗺️", .due = later},
              {.title = tr("Budget sheet"), .emoji = "📈", .due = soon},
              {.title = tr("One on one with Li"), .emoji = "👥"},
          }}}));

    store.m_lists.push_back(listWith("camping", tr("Camping Trip"), "#8A6A4F", "tent",
        {{tr("Packing"),
          {
              {.title = tr("Tent"), .emoji = "⛺"},
              {.title = tr("Sleeping bag"), .emoji = "🛏️"},
              {.title = tr("Air mattress"), .emoji = "🛌"},
              {.title = tr("Camping stove"), .emoji = "🔥"},
              {.title = tr("Gas canister"), .emoji = "🧯"},
              {.title = tr("Cooking pot"), .emoji = "🍳"},
              {.title = tr("Cutlery set"), .emoji = "🍴"},
              {.title = tr("Water bottles"), .emoji = "🚰"},
              {.title = tr("Head lamp"), .emoji = "🔦"},
              {.title = tr("First aid kit"), .emoji = "🩹", .due = soon},
              {.title = tr("Rain jacket"), .emoji = "🧥"},
              {.title = tr("Hiking boots"), .emoji = "🥾"},
              {.title = tr("Sunscreen"), .emoji = "🧴"},
              {.title = tr("Mosquito repellent"), .emoji = "🦟"},
              {.title = tr("Map and compass"), .emoji = "🧭"},
              {.title = tr("Firewood"), .emoji = "🪵", .due = later},
              {.title = tr("Trash bags"), .emoji = "🗑️"},
              {.title = tr("Camera"), .emoji = "📷"},
          }}}));

    store.m_lists.push_back(listWith("groceries", tr("Groceries"), "#F0762A", "pizza",
        {
            {tr("Bakery"),
             {
                 {.title = tr("Croissants"), .emoji = "🥐"},
                 {.title = tr("Bread"), .emoji = "🍞"},
                 {.title = tr("Bagels"), .emoji = "🥯"},
                 {.title = tr("Baguette"), .emoji = "🥖"},
             }},
            {tr("Dairy"),
             {
                 {.title = tr("Milk"), .emoji = "🥛", .due = soon},
                 {.title = tr("Cheese"), .emoji = "🧀"},
                 {.title = tr("Butter"), .emoji = "🧈"},
                 {.title = tr("Yogurt"), .emoji = "🥣"},
             }},
            {tr("Fruits"),
             {
                 {.title = tr("Bananas"), .emoji = "🍌"},
                 {.title = tr("Apples"), .emoji = "🍎"},
                 {.title = tr("Grapes"), .emoji = "🍇"},
                 {.title = tr("Oranges"), .emoji = "🍊"},
             }},
            {tr("Protein"),
             {
                 {.title = tr("Chicken"), .emoji = "🍗"},
                 {.title = tr("Fish"), .emoji = "🐟"},
                 {.title = tr("Eggs"), .emoji = "🥚", .due = later},
                 {.title = tr("Beef"), .emoji = "🥩"},
             }},
        }));

    store.m_lists.push_back(listWith("bookclub", tr("Book club"), "#8E5CD9", "book",
        {{tr("Reading"),
          {
              {.title = "The Overstory", .emoji = "🌳", .assignee = "Mei"},
              {.title = "Piranesi", .emoji = "🗿", .due = later},
              {.title = "Klara and the Sun", .emoji = "☀️"},
              {.title = "Project Hail Mary", .emoji = "🚀"},
              {.title = "The Left Hand of Darkness", .emoji = "❄️"},
              {.title = "Cloud Atlas", .emoji = "☁️"},
              {.title = "Station Eleven", .emoji = "🎭"},
              {.title = "The Dispossessed", .emoji = "🪐"},
              {.title = "A Memory Called Empire", .emoji = "🏛️"},
              {.title = "This Is How You Lose the Time War", .emoji = "💌"},
          }}}));

    store.m_lists.push_back(listWith("gardening", tr("Gardening"), "#F2B01E", "sun",
        {{tr("Garden"),
          {
              {.title = tr("Prune the roses"), .emoji = "🌹"},
              {.title = tr("Mow the lawn"), .emoji = "🌿", .due = soon},
              {.title = tr("Water the beds"), .emoji = "💧"},
              {.title = tr("Sow the lettuce"), .emoji = "🥬"},
              {.title = tr("Repot the ferns"), .emoji = "🪴"},
              {.title = tr("Mulch the border"), .emoji = "🍂"},
              {.title = tr("Check the gutters"), .emoji = "🏠"},
              {.title = tr("Stake the tomatoes"), .emoji = "🍅"},
              {.title = tr("Feed the citrus"), .emoji = "🍋"},
              {.title = tr("Cut back the lavender"), .emoji = "💜"},
              {.title = tr("Clean the tools"), .emoji = "🧰"},
              {.title = tr("Order compost"), .emoji = "🪵"},
              {.title = tr("Fix the hose"), .emoji = "🚿"},
              {.title = tr("Weed the path"), .emoji = "🌾"},
              {.title = tr("Plant bulbs"), .emoji = "🌷"},
              {.title = tr("Sharpen the shears"), .emoji = "✂️"},
              {.title = tr("Clean the pond"), .emoji = "🐸"},
          }}}));

    store.m_lists.push_back(listWith("plants", tr("Plants to get"), "#34C759", "bubble",
        {{tr("Nursery"),
          {
              {.title = tr("Monstera"), .emoji = "🌿"},
              {.title = tr("Snake plant"), .emoji = "🪴", .assignee = "Mei"},
              {.title = tr("Peace lily"), .emoji = "🌸"},
              {.title = tr("Pothos"), .emoji = "🍃"},
              {.title = tr("String of pearls"), .emoji = "🫧"},
          }}}));

    store.m_lists.push_back(listWith("familytasks", tr("Family Tasks"), "#7A63D9", "people",
        {{tr("Home"),
          {
              {.title = tr("Change the sheets"), .emoji = "🛏️"},
              {.title = tr("Empty the dishwasher"), .emoji = "🍽️", .due = soon, .repeat = Repeat::Weekly},
              {.title = tr("Take out the recycling"), .emoji = "♻️"},
              {.title = tr("Vacuum the stairs"), .emoji = "🧹"},
              {.title = tr("Clean the windows"), .emoji = "🪟"},
              {.title = tr("Fix the shelf"), .emoji = "🔨"},
              {.title = tr("Replace the filter"), .emoji = "🧽"},
              {.title = tr("Sort the mail"), .emoji = "📬"},
              {.title = tr("Pay the utilities"), .emoji = "💡", .due = later, .repeat = Repeat::Monthly},
              {.title = tr("Book the plumber"), .emoji = "🔧"},
              {.title = tr("Wash the car"), .emoji = "🚙"},
              {.title = tr("Buy light bulbs"), .emoji = "💡", .due = later},
              {.title = tr("Organise the cupboard"), .emoji = "📦"},
          }}}));

    return store;
}

Store& Store::sampleFor(Store& target)
{
    target = sample();
    return target;
}

const List* Store::list(const std::string& id) const
{
    for (const List& list : m_lists)
        if (list.id == id)
            return &list;
    return nullptr;
}

List* Store::list(const std::string& id)
{
    for (List& list : m_lists)
        if (list.id == id)
            return &list;
    return nullptr;
}

int Store::total(const List& list) const
{
    int count = 0;
    for (const Section& section : list.sections)
        count += int(section.items.size());
    return count;
}

int Store::open(const List& list) const
{
    int count = 0;
    for (const Section& section : list.sections)
        for (const Item& item : section.items)
            if (!item.done)
                ++count;
    return count;
}

int Store::completed(const List& list) const { return total(list) - open(list); }

SmartCounts Store::counts() const
{
    SmartCounts counts;
    const std::string day = today();
    for (const List& list : m_lists) {
        for (const Section& section : list.sections) {
            for (const Item& item : section.items) {
                if (item.done) {
                    ++counts.completed;
                    continue;
                }
                ++counts.all;
                if (!item.due.empty()) {
                    ++counts.scheduled;
                    // The card is what wants attention today: a reminder whose
                    // day has passed wants it as much as one dated today.
                    if (item.due <= day)
                        ++counts.today;
                }
                if (item.flagged)
                    ++counts.flagged;
                if (!item.assignee.empty())
                    ++counts.assigned;
            }
        }
    }
    return counts;
}

std::vector<Store::Entry> Store::entries(Smart smart) const
{
    std::vector<Entry> entries;
    const std::string day = today();
    for (const List& list : m_lists) {
        for (const Section& section : list.sections) {
            for (const Item& item : section.items) {
                bool match = false;
                switch (smart) {
                case Smart::Today:
                    match = !item.done && !item.due.empty() && item.due <= day;
                    break;
                case Smart::Scheduled:
                    match = !item.done && !item.due.empty();
                    break;
                case Smart::All:
                    match = !item.done;
                    break;
                case Smart::Flagged:
                    match = !item.done && item.flagged;
                    break;
                case Smart::Completed:
                    match = item.done;
                    break;
                case Smart::Assigned:
                    match = !item.done && !item.assignee.empty();
                    break;
                }
                if (match)
                    entries.push_back({&list, &section, &item});
            }
        }
    }
    return entries;
}

Item* Store::mutableItem(const std::string& listId, int section, int item)
{
    List* target = list(listId);
    if (!target || section < 0 || size_t(section) >= target->sections.size())
        return nullptr;
    auto& items = target->sections[size_t(section)].items;
    if (item < 0 || size_t(item) >= items.size())
        return nullptr;
    return &items[size_t(item)];
}

void Store::setDone(const std::string& listId, int section, int item, bool done)
{
    if (Item* data = mutableItem(listId, section, item))
        data->done = done;
}

bool Store::tick(const std::string& listId, int section, int item)
{
    Item* data = mutableItem(listId, section, item);
    if (!data)
        return false;
    // A repeating reminder is ticked off by being sent on to its next turn:
    // it stays open, dated again, instead of gathering in the completed list.
    if (!data->done && data->repeat != Repeat::Never && !data->due.empty()) {
        const std::string next = nextOccurrence(data->due, data->repeat, today());
        if (!next.empty()) {
            data->due = next;
            return true;
        }
    }
    data->done = !data->done;
    return false;
}

void Store::setFlagged(const std::string& listId, int section, int item, bool flagged)
{
    if (Item* data = mutableItem(listId, section, item))
        data->flagged = flagged;
}

void Store::setDue(const std::string& listId, int section, int item, const std::string& due)
{
    if (Item* data = mutableItem(listId, section, item))
        data->due = due;
}

void Store::setRepeat(const std::string& listId, int section, int item, Repeat repeat)
{
    Item* data = mutableItem(listId, section, item);
    if (!data)
        return;
    data->repeat = repeat;
    // A rule counts from a date: without one the reminder is dated today, so
    // the next turn is a real day rather than nothing.
    if (repeat != Repeat::Never && data->due.empty())
        data->due = today();
}

void Store::setAssignee(const std::string& listId, int section, int item, const std::string& name)
{
    if (Item* data = mutableItem(listId, section, item))
        data->assignee = name;
}

void Store::removeItem(const std::string& listId, int section, int item)
{
    List* target = list(listId);
    if (!target || section < 0 || size_t(section) >= target->sections.size())
        return;
    auto& items = target->sections[size_t(section)].items;
    if (item < 0 || size_t(item) >= items.size())
        return;
    items.erase(items.begin() + item);
}

void Store::moveItem(const std::string& listId, int section, int item, const std::string& toListId)
{
    List* from = list(listId);
    List* to = list(toListId);
    if (!from || !to || from == to || section < 0 || size_t(section) >= from->sections.size())
        return;
    auto& items = from->sections[size_t(section)].items;
    if (item < 0 || size_t(item) >= items.size())
        return;
    const Item moved = items[size_t(item)];
    items.erase(items.begin() + item);
    if (to->sections.empty())
        to->sections.push_back({std::string(), {}});
    to->sections.front().items.push_back(moved);
}

int Store::clearCompleted(const std::string& listId)
{
    List* target = list(listId);
    if (!target)
        return 0;
    int removed = 0;
    for (Section& section : target->sections) {
        auto& items = section.items;
        const size_t before = items.size();
        items.erase(std::remove_if(items.begin(), items.end(), [](const Item& item) { return item.done; }),
                    items.end());
        removed += int(before - items.size());
    }
    return removed;
}

void Store::addItem(const std::string& listId, const std::string& section,
                    const std::string& title, const std::string& emoji)
{
    List* target = list(listId);
    if (!target)
        return;
    for (Section& candidate : target->sections) {
        if (candidate.name == section) {
            candidate.items.push_back({.title = title, .emoji = emoji});
            return;
        }
    }
    target->sections.push_back({section, {{.title = title, .emoji = emoji}}});
}

std::string Store::addList(const std::string& name)
{
    // The tiles cycle through this palette, so a new list never lands on the
    // same colour as the one before it.
    static const char* kColors[] = {"#2F8BF5", "#F2557F", "#8E6BD9", "#F1A45F",
                                    "#43B581", "#5C9BD6", "#E2574C", "#8A6A4F"};
    static const char* kIcons[] = {"list", "heart", "star", "tent",
                                   "book", "sun", "bubble", "people"};
    constexpr size_t kCount = sizeof(kColors) / sizeof(kColors[0]);

    const std::string base = "list-" + std::to_string(std::time(nullptr));
    std::string id = base;
    for (int suffix = 2; list(id); ++suffix)
        id = base + "-" + std::to_string(suffix);

    List created;
    created.id = id;
    created.name = name;
    created.color = kColors[m_lists.size() % kCount];
    created.icon = kIcons[m_lists.size() % kCount];
    // No section yet: the first reminder makes one, named after the list.
    m_lists.push_back(std::move(created));
    return id;
}

void Store::renameList(const std::string& id, const std::string& name)
{
    if (name.empty())
        return;
    List* target = list(id);
    if (target)
        target->name = name;
}

bool Store::removeList(const std::string& id)
{
    const auto found = std::find_if(m_lists.begin(), m_lists.end(),
                                    [&](const List& item) { return item.id == id; });
    if (found == m_lists.end())
        return false;
    m_lists.erase(found);
    return true;
}

bool Store::moveList(const std::string& id, int delta)
{
    const auto found = std::find_if(m_lists.begin(), m_lists.end(),
                                    [&](const List& item) { return item.id == id; });
    if (found == m_lists.end() || delta == 0)
        return false;
    const auto index = std::distance(m_lists.begin(), found);
    const auto target = index + delta;
    if (target < 0 || target >= std::distance(m_lists.begin(), m_lists.end()))
        return false;
    std::swap(m_lists[size_t(index)], m_lists[size_t(target)]);
    return true;
}

void Store::addSection(const std::string& listId, const std::string& name)
{
    if (name.empty())
        return;
    List* target = list(listId);
    if (!target)
        return;
    for (const Section& section : target->sections)
        if (section.name == name)
            return;
    target->sections.push_back({name, {}});
}

void Store::removeSection(const std::string& listId, const std::string& name)
{
    List* target = list(listId);
    if (!target)
        return;
    target->sections.erase(std::remove_if(target->sections.begin(), target->sections.end(),
                                          [&](const Section& section) { return section.name == name; }),
                           target->sections.end());
}

std::string Store::isoDay(int daysAhead) { return isoTomorrow(daysAhead); }

std::string Store::today() { return isoTomorrow(0); }

std::string Store::addDays(const std::string& iso, int days)
{
    std::tm day{};
    if (!parseIso(iso, day))
        return {};
    day.tm_mday += days;
    return isoFrom(day);
}

int Store::daysBetween(const std::string& from, const std::string& to)
{
    std::tm start{};
    std::tm end{};
    if (!parseIso(from, start) || !parseIso(to, end))
        return 0;
    const std::time_t first = std::mktime(&start);
    const std::time_t last = std::mktime(&end);
    if (first == std::time_t(-1) || last == std::time_t(-1))
        return 0;
    const double days = double(last - first) / (60 * 60 * 24);
    return int(std::llround(days));
}

std::string Store::nextOccurrence(const std::string& due, Repeat repeat, const std::string& day)
{
    if (repeat == Repeat::Never || due.empty())
        return {};
    std::tm base{};
    if (!parseIso(due, base))
        return {};
    const std::string from = day.empty() ? today() : day;
    // Still ahead of the day it is counted from: nothing has to move yet.
    if (due > from)
        return due;

    switch (repeat) {
    case Repeat::Daily:
        return addDays(from, 1);
    case Repeat::Weekdays: {
        std::string next = addDays(from, 1);
        // A weekday rule skips the weekend: from Friday it lands on Monday.
        for (int guard = 0; guard < 7 && weekDay(next) > 5; ++guard)
            next = addDays(next, 1);
        return next;
    }
    case Repeat::Weekly: {
        // On the reminder's own weekday, a week at a time, even when several
        // turns were missed at once.
        std::string next = due;
        for (int guard = 0; guard < 600 && next <= from; ++guard)
            next = addDays(next, 7);
        return next > from ? next : std::string();
    }
    case Repeat::Monthly:
    case Repeat::Yearly: {
        const int months = repeat == Repeat::Yearly ? 12 : 1;
        const int year = base.tm_year + 1900;
        const int month = base.tm_mon + 1;
        const int dayOfMonth = base.tm_mday;
        const int start = year * 12 + (month - 1);
        for (int step = months; step <= 1200; step += months) {
            const int index = start + step;
            const int targetYear = index / 12;
            const int targetMonth = index % 12 + 1;
            // The 31st of a month that is shorter falls on its last day.
            const std::string candidate = isoOf(targetYear, targetMonth,
                                                std::min(dayOfMonth, daysInMonth(targetYear, targetMonth)));
            if (candidate > from)
                return candidate;
        }
        return {};
    }
    case Repeat::Never:
        break;
    }
    return {};
}

std::string Store::path()
{
    const char* data = std::getenv("XDG_DATA_HOME");
    std::filesystem::path base;
    if (data && *data) {
        base = data;
    } else {
        if (const char* home = std::getenv("HOME"))
            base = std::filesystem::path(home) / ".local" / "share";
    }
    return (base / "lingmo-reminders" / "store.json").string();
}

Store Store::fromJson(const std::string& text)
{
    Store store;
    const std::optional<Value> root = Value::parse(text);
    if (!root || !root->isObject())
        return store;
    const Value& settings = (*root)["settings"];
    store.m_sortOrder = int(settings["sortOrder"].toInt(0));
    if (store.m_sortOrder < 0 || store.m_sortOrder > 2)
        store.m_sortOrder = 0;
    store.m_hideCompleted = settings["hideCompleted"].toBool(false);
    store.m_sidebarWidth = int(settings["sidebarWidth"].toInt(0));
    if (store.m_sidebarWidth < 0)
        store.m_sidebarWidth = 0;
    for (const Value& entry : (*root)["lists"].toArray()) {
        List list;
        list.id = entry["id"].toString();
        list.name = entry["name"].toString();
        list.color = entry["color"].toString("#2F8BF5");
        list.icon = entry["icon"].toString("list");
        if (list.id.empty())
            continue;
        for (const Value& sectionValue : entry["sections"].toArray()) {
            Section section;
            section.name = sectionValue["name"].toString();
            for (const Value& itemValue : sectionValue["items"].toArray()) {
                Item item;
                item.title = itemValue["title"].toString();
                item.emoji = itemValue["emoji"].toString();
                item.done = itemValue["done"].toBool();
                item.flagged = itemValue["flagged"].toBool();
                item.assignee = itemValue["assignee"].toString();
                item.due = itemValue["due"].toString();
                item.repeat = repeatOf(itemValue["repeat"].toString());
                if (!item.title.empty())
                    section.items.push_back(std::move(item));
            }
            list.sections.push_back(std::move(section));
        }
        store.m_lists.push_back(std::move(list));
    }
    return store;
}

std::string Store::toJson(bool indented) const
{
    Value root = Value::object();
    Value lists = Value::Array {};
    for (const List& list : m_lists) {
        Value entry = Value::object();
        entry.insert("id", list.id);
        entry.insert("name", list.name);
        entry.insert("color", list.color);
        entry.insert("icon", list.icon);
        Value sections = Value::Array {};
        for (const Section& section : list.sections) {
            Value sectionValue = Value::object();
            sectionValue.insert("name", section.name);
            Value items = Value::Array {};
            for (const Item& item : section.items) {
                Value itemValue = Value::object();
                itemValue.insert("title", item.title);
                itemValue.insert("emoji", item.emoji);
                itemValue.insert("done", item.done);
                itemValue.insert("flagged", item.flagged);
                if (!item.assignee.empty())
                    itemValue.insert("assignee", item.assignee);
                if (!item.due.empty())
                    itemValue.insert("due", item.due);
                if (item.repeat != Repeat::Never)
                    itemValue.insert("repeat", std::string(repeatToken(item.repeat)));
                items.append(std::move(itemValue));
            }
            sectionValue.insert("items", std::move(items));
            sections.append(std::move(sectionValue));
        }
        entry.insert("sections", std::move(sections));
        lists.append(std::move(entry));
    }
    root.insert("lists", std::move(lists));
    Value settings = Value::object();
    settings.insert("sortOrder", int64_t(m_sortOrder));
    settings.insert("hideCompleted", m_hideCompleted);
    if (m_sidebarWidth > 0)
        settings.insert("sidebarWidth", int64_t(m_sidebarWidth));
    root.insert("settings", std::move(settings));
    return root.serialize(!indented);
}

bool Store::save() const
{
    if (!m_persistent)
        return false;
    const std::filesystem::path file(path());
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (!out)
        return false;
    out << toJson(true) << '\n';
    return bool(out);
}

Store Store::load()
{
    const std::string file = path();
    std::ifstream in(file, std::ios::binary);
    if (in) {
        std::ostringstream text;
        text << in.rdbuf();
        Store store = fromJson(text.str());
        if (!store.m_lists.empty()) {
            store.m_persistent = true;
            return store;
        }
    }
    Store store = sample();
    store.m_persistent = true;
    store.save();
    return store;
}

} // namespace Reminders
