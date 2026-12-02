// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cstdlib>
#include <filesystem>
#include <string>

#include "reminderswindow.h"
#include "ui/application.h"
#include "ui/test_input.h"
#include "ui/view.h"
#include "ui/theme.h"
#include "ui/window.h"

int main(int argc, char** argv)
{
    if (argc != 2)
        return 1;
    std::filesystem::create_directories(argv[1]);
    // A fresh data directory, so the preview always shows the seed lists.
    const std::string data = std::string(argv[1]) + "/data";
    std::error_code error;
    std::filesystem::remove_all(data, error);
    setenv("XDG_DATA_HOME", data.c_str(), 1);

    Lingmo::ui::Application app(argc, argv, Lingmo::ui::Application::Platform::Headless);

    for (bool dark : {false, true}) {
        Lingmo::ui::Theme::setCurrent(dark ? Lingmo::ui::Theme::dark() : Lingmo::ui::Theme::light());
        Reminders::RemindersWindow window;
        window.selectList("groceries");
        window.window().setScale(1.0);
        window.show();
        const std::string suffix = dark ? "dark" : "light";
        if (!window.window().grab().savePng(std::string(argv[1]) + "/reminders-" + suffix + ".png"))
            return 2;
        // A second shot with two reminders ticked off: the checked circle and
        // the completed line have to read, not just the empty state. The press
        // goes to the row itself, so the checkbox's hit box is covered too.
        const auto findRow = [](Lingmo::ui::View* root, const std::string& name,
                                const auto& self) -> Lingmo::ui::View* {
            if (!root)
                return nullptr;
            if (root->name() == name)
                return root;
            for (const auto& child : root->children())
                if (Lingmo::ui::View* hit = self(child.get(), name, self))
                    return hit;
            return nullptr;
        };
        // Both shots start from the same unticked row, whatever the last
        // iteration left in the store.
        window.store().setDone("groceries", 0, 0, false);
        window.refresh();
        // Laying out is what a frame does; the row has no place on screen
        // until one has been drawn.
        window.window().grab();
        Lingmo::ui::View* row = findRow(window.window().contentView(), "item-row-0-0", findRow);
        if (!row)
            return 3;
        Lingmo::ui::TestInput::click(window.window(), row->mapToWindow({12, 21}));

        const Reminders::List* groceries = window.store().list("groceries");
        if (!groceries || groceries->sections.empty() || groceries->sections[0].items.empty()
            || !groceries->sections[0].items[0].done)
            return 3;
        window.store().setDone("groceries", 1, 0, true);
        window.refresh();
        if (!window.window().grab().savePng(std::string(argv[1]) + "/reminders-" + suffix + "-done.png"))
            return 2;
        if (!dark) {
            // The search filters the page as it is typed.
            window.setSearch("mil");
            if (!window.window().grab().savePng(std::string(argv[1]) + "/reminders-search.png"))
                return 2;
            window.setSearch("");
            window.refresh();
        }
    }
    return 0;
}
