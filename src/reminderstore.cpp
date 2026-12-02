// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "reminderstore.h"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "base/json.h"

namespace Reminders {
namespace {

using base::json::Value;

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

    store.m_lists.push_back(listWith("reminders", "Reminders", "#2F8BF5", "list",
        {{"Reminders",
          {
              {.title = "Water the plants", .emoji = "🌱"},
              {.title = "Call the dentist", .emoji = "☎️"},
              {.title = "Renew the passport", .emoji = "🛂", .due = soon},
              {.title = "Book the train tickets", .emoji = "🚆", .due = today()},
              {.title = "Read the camera manual", .emoji = "📘"},
              {.title = "Back up the laptop", .emoji = "💾"},
              {.title = "Pay the deposit", .emoji = "💳", .due = later},
              {.title = "Order new glasses", .emoji = "👓"},
              {.title = "Write the week summary", .emoji = "✍️"},
              {.title = "Sort the holiday photos", .emoji = "🖼️"},
          }}}));

    store.m_lists.push_back(listWith("family", "Family", "#F2557F", "heart",
        {{"Family",
          {
              {.title = "Sunday lunch", .emoji = "🍲"},
              {.title = "Grandma's birthday", .emoji = "🎂", .due = soon},
              {.title = "Fix the bike", .emoji = "🚲", .due = later},
              {.title = "Movie night", .emoji = "🎬"},
              {.title = "Sign the school form", .emoji = "📄"},
              {.title = "Wash the winter coats", .emoji = "🧥"},
              {.title = "Visit uncle Wei", .emoji = "🚗"},
          }}}));

    store.m_lists.push_back(listWith("work", "Work", "#2F8BF5", "star",
        {{"Work",
          {
              {.title = "Sprint review", .emoji = "📊", .due = soon},
              {.title = "Reply to Ana", .emoji = "✉️"},
              {.title = "Update the roadmap", .emoji = "🗺️", .due = later},
              {.title = "Budget sheet", .emoji = "📈", .due = soon},
              {.title = "One on one with Li", .emoji = "👥"},
          }}}));

    store.m_lists.push_back(listWith("camping", "Camping Trip", "#8A6A4F", "tent",
        {{"Packing",
          {
              {.title = "Tent", .emoji = "⛺"},
              {.title = "Sleeping bag", .emoji = "🛏️"},
              {.title = "Air mattress", .emoji = "🛌"},
              {.title = "Camping stove", .emoji = "🔥"},
              {.title = "Gas canister", .emoji = "🧯"},
              {.title = "Cooking pot", .emoji = "🍳"},
              {.title = "Cutlery set", .emoji = "🍴"},
              {.title = "Water bottles", .emoji = "🚰"},
              {.title = "Head lamp", .emoji = "🔦"},
              {.title = "First aid kit", .emoji = "🩹", .due = soon},
              {.title = "Rain jacket", .emoji = "🧥"},
              {.title = "Hiking boots", .emoji = "🥾"},
              {.title = "Sunscreen", .emoji = "🧴"},
              {.title = "Mosquito repellent", .emoji = "🦟"},
              {.title = "Map and compass", .emoji = "🧭"},
              {.title = "Firewood", .emoji = "🪵", .due = later},
              {.title = "Trash bags", .emoji = "🗑️"},
              {.title = "Camera", .emoji = "📷"},
          }}}));

    store.m_lists.push_back(listWith("groceries", "Groceries", "#F0762A", "pizza",
        {
            {"Bakery",
             {
                 {.title = "Croissants", .emoji = "🥐"},
                 {.title = "Bread", .emoji = "🍞"},
                 {.title = "Bagels", .emoji = "🥯"},
                 {.title = "Baguette", .emoji = "🥖"},
             }},
            {"Dairy",
             {
                 {.title = "Milk", .emoji = "🥛", .due = soon},
                 {.title = "Cheese", .emoji = "🧀"},
                 {.title = "Butter", .emoji = "🧈"},
                 {.title = "Yogurt", .emoji = "🥣"},
             }},
            {"Fruits",
             {
                 {.title = "Bananas", .emoji = "🍌"},
                 {.title = "Apples", .emoji = "🍎"},
                 {.title = "Grapes", .emoji = "🍇"},
                 {.title = "Oranges", .emoji = "🍊"},
             }},
            {"Protein",
             {
                 {.title = "Chicken", .emoji = "🍗"},
                 {.title = "Fish", .emoji = "🐟"},
                 {.title = "Eggs", .emoji = "🥚", .due = later},
                 {.title = "Beef", .emoji = "🥩"},
             }},
        }));

    store.m_lists.push_back(listWith("bookclub", "Book club", "#8E5CD9", "book",
        {{"Reading",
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

    store.m_lists.push_back(listWith("gardening", "Gardening", "#F2B01E", "sun",
        {{"Garden",
          {
              {.title = "Prune the roses", .emoji = "🌹"},
              {.title = "Mow the lawn", .emoji = "🌿", .due = soon},
              {.title = "Water the beds", .emoji = "💧"},
              {.title = "Sow the lettuce", .emoji = "🥬"},
              {.title = "Repot the ferns", .emoji = "🪴"},
              {.title = "Mulch the border", .emoji = "🍂"},
              {.title = "Check the gutters", .emoji = "🏠"},
              {.title = "Stake the tomatoes", .emoji = "🍅"},
              {.title = "Feed the citrus", .emoji = "🍋"},
              {.title = "Cut back the lavender", .emoji = "💜"},
              {.title = "Clean the tools", .emoji = "🧰"},
              {.title = "Order compost", .emoji = "🪵"},
              {.title = "Fix the hose", .emoji = "🚿"},
              {.title = "Weed the path", .emoji = "🌾"},
              {.title = "Plant bulbs", .emoji = "🌷"},
              {.title = "Sharpen the shears", .emoji = "✂️"},
              {.title = "Clean the pond", .emoji = "🐸"},
          }}}));

    store.m_lists.push_back(listWith("plants", "Plants to get", "#34C759", "bubble",
        {{"Nursery",
          {
              {.title = "Monstera", .emoji = "🌿"},
              {.title = "Snake plant", .emoji = "🪴", .assignee = "Mei"},
              {.title = "Peace lily", .emoji = "🌸"},
              {.title = "Pothos", .emoji = "🍃"},
              {.title = "String of pearls", .emoji = "🫧"},
          }}}));

    store.m_lists.push_back(listWith("familytasks", "Family Tasks", "#7A63D9", "people",
        {{"Home",
          {
              {.title = "Change the sheets", .emoji = "🛏️"},
              {.title = "Empty the dishwasher", .emoji = "🍽️"},
              {.title = "Take out the recycling", .emoji = "♻️"},
              {.title = "Vacuum the stairs", .emoji = "🧹"},
              {.title = "Clean the windows", .emoji = "🪟"},
              {.title = "Fix the shelf", .emoji = "🔨"},
              {.title = "Replace the filter", .emoji = "🧽"},
              {.title = "Sort the mail", .emoji = "📬"},
              {.title = "Pay the utilities", .emoji = "💡"},
              {.title = "Book the plumber", .emoji = "🔧"},
              {.title = "Wash the car", .emoji = "🚙"},
              {.title = "Buy light bulbs", .emoji = "💡", .due = later},
              {.title = "Organise the cupboard", .emoji = "📦"},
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
                    if (item.due == day)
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
                    match = !item.done && item.due == day;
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

void Store::setDone(const std::string& listId, int section, int item, bool done)
{
    List* target = list(listId);
    if (!target || section < 0 || size_t(section) >= target->sections.size())
        return;
    auto& items = target->sections[size_t(section)].items;
    if (item < 0 || size_t(item) >= items.size())
        return;
    items[size_t(item)].done = done;
}

void Store::setFlagged(const std::string& listId, int section, int item, bool flagged)
{
    List* target = list(listId);
    if (!target || section < 0 || size_t(section) >= target->sections.size())
        return;
    auto& items = target->sections[size_t(section)].items;
    if (item < 0 || size_t(item) >= items.size())
        return;
    items[size_t(item)].flagged = flagged;
}

void Store::setDue(const std::string& listId, int section, int item, const std::string& due)
{
    List* target = list(listId);
    if (!target || section < 0 || size_t(section) >= target->sections.size())
        return;
    auto& items = target->sections[size_t(section)].items;
    if (item < 0 || size_t(item) >= items.size())
        return;
    items[size_t(item)].due = due;
}

void Store::setAssignee(const std::string& listId, int section, int item, const std::string& name)
{
    List* target = list(listId);
    if (!target || section < 0 || size_t(section) >= target->sections.size())
        return;
    auto& items = target->sections[size_t(section)].items;
    if (item < 0 || size_t(item) >= items.size())
        return;
    items[size_t(item)].assignee = name;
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
