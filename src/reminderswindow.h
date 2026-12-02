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
class NoticeService;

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
    void clearSearch();
    void toggleHideCompleted();

    // How the page orders its sections. The order is a view setting, so it is
    // not written to the store.
    enum class Sort {
        Manual,
        Title,
        Due,
    };
    Sort sort() const { return m_sort; }
    void setSort(Sort sort);

    // The sidebar's width, in logical pixels, as the splitter left it. The
    // narrowest it goes is one card across, which is where the cards stop
    // being a grid.
    double sidebarWidth() const;
    // Clamped to what the window has room for; the store keeps the choice.
    void setSidebarWidth(double width);
    void saveSidebarWidth();
    static constexpr double kSidebarMinWidth = 180;
    static constexpr double kSidebarDefaultWidth = 392;

    // Edits the store, then refreshes both panes.
    void toggleItem(const std::string& listId, int section, int item);
    void toggleFlag(const std::string& listId, int section, int item);
    void setDue(const std::string& listId, int section, int item, const std::string& due);
    void setRepeat(const std::string& listId, int section, int item, Repeat repeat);
    void assignItem(const std::string& listId, int section, int item, const std::string& name);
    void addItem(const std::string& listId, const std::string& section);
    // The plus in the toolbar: a new reminder in what the page shows.
    void addItemToCurrent();
    void renameItem(const std::string& listId, int section, int item, const std::string& title);
    void removeItem(const std::string& listId, int section, int item);
    void moveItem(const std::string& listId, int section, int item, const std::string& toListId);
    void renameSection(const std::string& listId, const std::string& from, const std::string& to);
    // Drops a section, after a confirmation, with everything inside it.
    void deleteSection(const std::string& listId, const std::string& name);
    void clearCompleted();

    // Lists: a new one, a rename, or removing one with everything in it.
    void createList();
    void renameList(const std::string& id, const std::string& name);
    void deleteList(const std::string& id);
    // Appends an empty section and opens it for a name.
    void addSection(const std::string& listId);
    // Swaps the list with its neighbour in the sidebar.
    void moveList(const std::string& id, int delta);

    // The page as plain text, for the share button.
    std::string pageAsText() const;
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

    // Announcing what comes due, unless the background copy of the app is
    // already doing it.
    void startNotices();

    std::unique_ptr<Lingmo::ui::Window> m_window;
    std::unique_ptr<Store> m_store;
    std::unique_ptr<NoticeService> m_notices;
    Root* m_root = nullptr;
    SidebarView* m_sidebar = nullptr;
    DetailView* m_detail = nullptr;
    HeaderBar* m_headerBar = nullptr;

    Mode m_mode = Mode::List;
    std::string m_listId;
    Smart m_smart = Smart::Today;
    std::string m_search;
    bool m_hideCompleted = false;
    Sort m_sort = Sort::Manual;
    double m_sidebarWidth = kSidebarDefaultWidth;
};

} // namespace Reminders
