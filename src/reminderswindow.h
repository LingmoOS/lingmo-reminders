// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <memory>
#include <string>

#include "reminderstore.h"
#include "ui/geometry.h"

namespace Lingmo::ui {
class Window;
}

namespace Reminders {

class Root;
class SidebarView;
class DetailView;
class HeaderBar;

// The reminder lists and their items, in one window: the smart cards and the
// lists down the side, the chosen list's sections on the right.
class RemindersWindow
{
public:
    RemindersWindow();
    ~RemindersWindow();

    void show();
    Lingmo::ui::Window& window();
    Store& store() { return *m_store; }

    // What the right pane shows.
    enum class Mode {
        List,
        Smart,
    };
    Mode mode() const { return m_mode; }
    const std::string& listId() const { return m_listId; }
    Smart smart() const { return m_smart; }
    const std::string& search() const { return m_search; }
    bool hideCompleted() const { return m_hideCompleted; }

    void selectList(const std::string& id);
    void selectSmart(Smart smart);
    void setSearch(const std::string& text);
    void toggleHideCompleted();

    // Edits the store, then refreshes both panes.
    void toggleItem(const std::string& listId, int section, int item);
    void addItem(const std::string& listId, const std::string& section);
    // The plus in the toolbar: a new reminder in what the page shows.
    void addItemToCurrent();
    void renameItem(const std::string& listId, int section, int item, const std::string& title);
    void removeItem(const std::string& listId, int section, int item);
    void clearCompleted();
    // Rebuilds both panes from the store.
    void refresh();
    // The same, once the current event has been delivered: a row may be in the
    // middle of its own input handling when it asks for it.
    void scheduleRefresh();

    const Item* itemAt(const std::string& listId, int section, int item) const;

    // The title and accent of whatever the right pane is showing.
    std::string heading() const;
    Lingmo::ui::Color accent() const;

private:
    friend class Root;
    friend class SidebarView;
    friend class DetailView;

    std::unique_ptr<Lingmo::ui::Window> m_window;
    std::unique_ptr<Store> m_store;
    Root* m_root = nullptr;
    SidebarView* m_sidebar = nullptr;
    DetailView* m_detail = nullptr;
    HeaderBar* m_headerBar = nullptr;

    Mode m_mode = Mode::List;
    std::string m_listId;
    Smart m_smart = Smart::Today;
    std::string m_search;
    bool m_hideCompleted = false;
};

} // namespace Reminders
