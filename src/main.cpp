// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cstdio>
#include <string>

#include "base/i18n.h"
#include "reminderswindow.h"
#include "ui/application.h"

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--version") {
            std::puts("Lingmo Reminders " REMINDERS_VERSION);
            return 0;
        }
        if (arg == "--help" || arg == "-h") {
            std::puts("Usage: lingmo-reminders [--version]");
            return 0;
        }
    }

    Lingmo::ui::Application app(argc, argv);
    Lingmo::I18n::setDomain("lingmo-reminders");
    app.setApplicationId("lingmo-reminders");

    Reminders::RemindersWindow window;
    window.show();
    return app.run();
}
