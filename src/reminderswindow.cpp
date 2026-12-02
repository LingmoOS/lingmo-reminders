// SPDX-FileCopyrightText: 2026 LingmoOS Contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "reminderswindow.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "base/event_loop.h"
#include "ui/application.h"
#include "glyphs.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/path.h"
#include "ui/scroll_view.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/view.h"
#include "ui/window.h"
#include "ui/window_header.h"

namespace Reminders {
namespace {

using namespace Lingmo;
using ui::Color;
using ui::Label;
using ui::Painter;
using ui::RectF;
using ui::ScrollView;
using ui::SizeF;

constexpr double kHeaderHeight = 46;
constexpr double kSidebarWidth = 392;
constexpr double kMargin = 16;
constexpr double kCardGap = 12;
constexpr double kCardHeight = 92;
constexpr double kCardRadius = 12;
constexpr double kListRowHeight = 44;
constexpr double kRowHeight = 42;
constexpr double kSectionHeader = 34;
constexpr double kPageMargin = 28;

// The blue a selected list sits in, as the reference does.
const Color kSelection = Color::rgb(0x2F8BF5);

Color fromHex(const std::string& hex, Color fallback)
{
    if (hex.size() != 7 || hex.front() != '#')
        return fallback;
    char* end = nullptr;
    const unsigned long value = std::strtoul(hex.c_str() + 1, &end, 16);
    if (end != hex.c_str() + 7)
        return fallback;
    return Color::rgb(uint32_t(value));
}

Color listColor(const List& list) { return fromHex(list.color, kSelection); }

bool isShared(const List& list)
{
    for (const Section& section : list.sections)
        for (const Item& item : section.items)
            if (!item.assignee.empty())
                return true;
    return false;
}

struct SmartInfo {
    Smart smart;
    const char* label;
    const char* glyph;
    uint32_t color;
};

const SmartInfo kSmartInfo[] = {
    {Smart::Today, "今天", "calendar", 0x4A9DF0},
    {Smart::Scheduled, "计划", "calendar-grid", 0xEE6D72},
    {Smart::All, "全部", "tray", 0x5C5C60},
    {Smart::Flagged, "旗标", "flag", 0xF1A45F},
    {Smart::Completed, "已完成", "check", 0x8F8F94},
    {Smart::Assigned, "已分配", "person", 0x7BC878},
};

const SmartInfo& smartInfo(Smart smart)
{
    for (const SmartInfo& info : kSmartInfo)
        if (info.smart == smart)
            return info;
    return kSmartInfo[0];
}

std::string lowered(std::string text)
{
    for (char& c : text)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

bool matches(const std::string& needle, const std::string& title)
{
    return needle.empty() || lowered(title).find(needle) != std::string::npos;
}

// A word in the page that answers a press: Clear, Hide.
class LinkLabel : public Label
{
public:
    using Label::Label;
    std::function<void()> onClicked;
    bool acceptsPointer() const override { return true; }

protected:
    void pointerPress(const ui::PointerEvent&) override
    {
        if (onClicked)
            onClicked();
    }
};

class GlyphButton : public ui::View
{
public:
    explicit GlyphButton(std::string glyph, double size = 16)
        : m_glyph(std::move(glyph))
        , m_size(size)
    {
        setName("glyph-");
        setTracksHover(true);
    }
    std::function<void()> onClicked;
    SizeF sizeHint() const override { return {28, 28}; }
    bool acceptsPointer() const override { return true; }

protected:
    void paint(Painter& painter) override
    {
        const auto& theme = ui::Theme::current();
        const RectF rect = localRect();
        if (isHovered() || m_pressed)
            painter.fillRoundedRect(rect, 7, theme.text.withAlpha(m_pressed ? 0.12 : 0.07));
        const RectF box {(rect.width - m_size) / 2, (rect.height - m_size) / 2, m_size, m_size};
        glyphs::draw(painter, m_glyph, box, theme.text.withAlpha(0.8), 1.7);
    }
    void pointerPress(const ui::PointerEvent&) override
    {
        m_pressed = true;
        requestPaint();
    }
    void pointerRelease(const ui::PointerEvent& event) override
    {
        if (!m_pressed)
            return;
        m_pressed = false;
        requestPaint();
        if (localRect().contains(event.position) && onClicked)
            onClicked();
    }
    void hoverChanged() override { requestPaint(); }

private:
    std::string m_glyph;
    double m_size;
    bool m_pressed = false;
};

// One of the six coloured cards above My Lists.
class SmartCard : public ui::View
{
public:
    SmartCard(Smart smart, int count)
        : m_smart(smart)
        , m_color(Color::rgb(smartInfo(smart).color))
    {
        setName("smart-card");
        setTracksHover(true);
        m_count = addChild<Label>(std::to_string(count));
        m_count->setFontSize(19);
        m_count->setWeight(500);
        m_count->setColor(ui::ColorRecipe{Color{255, 255, 255, 255}});
        m_count->setTextAlignment(Label::TextAlignment::Right);
        m_count->setVerticallyCentered(true);
        m_name = addChild<Label>(smartInfo(smart).label);
        m_name->setFontSize(13.5);
        m_name->setWeight(500);
        m_name->setColor(ui::ColorRecipe{Color{255, 255, 255, 232}});
        m_name->setElide(Label::Elide::Right);
    }
    std::function<void()> onClicked;
    bool acceptsPointer() const override { return true; }
    SizeF sizeHint() const override { return {0, kCardHeight}; }

protected:
    void layout() override
    {
        const RectF rect = localRect();
        m_count->setGeometry({rect.width - 64, 11, 48, 26});
        m_name->setGeometry({kMargin, rect.height - 33, std::max(0.0, rect.width - 2 * kMargin), 20});
    }
    void paint(Painter& painter) override
    {
        const RectF rect = localRect();
        const Color top = m_color.lighter(1.0 + (isHovered() ? 0.12 : 0.07));
        painter.fillRoundedRect(rect, kCardRadius, ui::LinearGradient::vertical(rect, top, m_color));
        glyphs::draw(painter, smartInfo(m_smart).glyph, {kMargin, 12, 21, 21},
                     Color{255, 255, 255, 245}, 1.8);
    }
    void hoverChanged() override { requestPaint(); }
    void pointerRelease(const ui::PointerEvent& event) override
    {
        if (localRect().contains(event.position) && onClicked)
            onClicked();
    }

private:
    Smart m_smart;
    Color m_color;
    Label* m_count = nullptr;
    Label* m_name = nullptr;
};

// A list in the sidebar: its coloured tile and glyph, its name, its count.
class ListRow : public ui::View
{
public:
    ListRow(const List& list, int count, bool current, bool shared)
        : m_color(listColor(list))
        , m_glyph(list.icon)
        , m_current(current)
        , m_shared(shared)
    {
        setName("list-row");
        setTracksHover(true);
        const Color ink = current ? Color{255, 255, 255, 255} : ui::Theme::current().text;
        m_name = addChild<Label>(list.name);
        m_name->setFontSize(14.5);
        m_name->setElide(Label::Elide::Right);
        m_name->setColor(ui::ColorRecipe{ink});
        m_count = addChild<Label>(std::to_string(count));
        m_count->setFontSize(13.5);
        m_count->setTextAlignment(Label::TextAlignment::Right);
        m_count->setVerticallyCentered(true);
        m_count->setColor(ui::ColorRecipe{current ? Color{255, 255, 255, 215}
                                                 : ui::Theme::current().text.withAlpha(0.42)});
    }
    std::function<void()> onClicked;
    bool acceptsPointer() const override { return true; }
    SizeF sizeHint() const override { return {0, kListRowHeight}; }

protected:
    void layout() override
    {
        const RectF rect = localRect();
        m_name->setGeometry({52, 0, std::max(0.0, rect.width - 52 - 64), rect.height});
        m_count->setGeometry({rect.width - 54, 0, 40, rect.height});
    }
    void paint(Painter& painter) override
    {
        const auto& theme = ui::Theme::current();
        const RectF rect = localRect();
        if (m_current)
            painter.fillRoundedRect(rect, 8, kSelection);
        else if (isHovered())
            painter.fillRoundedRect(rect, 8, theme.text.withAlpha(0.05));
        const double tile = 26;
        const RectF disc {12, (rect.height - tile) / 2, tile, tile};
        painter.fillEllipse(disc, m_color);
        glyphs::draw(painter, m_glyph, {disc.x + 4, disc.y + 4, tile - 8, tile - 8},
                     Color{255, 255, 255, 250}, 1.5);
        if (m_shared) {
            const Color ink = m_current ? Color{255, 255, 255, 205} : theme.text.withAlpha(0.38);
            glyphs::draw(painter, "person", {rect.width - 78, (rect.height - 12) / 2, 12, 12}, ink, 1.3);
        }
    }
    void hoverChanged() override { requestPaint(); }
    void pointerRelease(const ui::PointerEvent& event) override
    {
        if (localRect().contains(event.position) && onClicked)
            onClicked();
    }

private:
    Color m_color;
    std::string m_glyph;
    bool m_current;
    bool m_shared;
    Label* m_name = nullptr;
    Label* m_count = nullptr;
};

} // namespace

// A reminder: a checkbox, its emoji and its title. A press on the box ticks it
// off; a double click on the title renames it.
class ItemRow : public ui::View
{
public:
    ItemRow(RemindersWindow& owner, std::string listId, int section, int item, const Item& data)
        : m_owner(owner)
        , m_listId(std::move(listId))
        , m_section(section)
        , m_item(item)
        , m_done(data.done)
        , m_startEmpty(data.title.empty())
    {
        setName("item-row-" + std::to_string(section) + "-" + std::to_string(item));
        setTracksHover(true);
        m_text = addChild<Label>(labelText(data));
        m_text->setFontSize(14.5);
        m_text->setElide(Label::Elide::Right);
        m_text->setColor(ui::ColorRecipe{data.done ? ui::Theme::current().text.withAlpha(0.35)
                                                   : ui::Theme::current().text});
        m_editor = addChild<ui::TextField>();
        m_editor->setFrameVisible(false);
        m_editor->setFontSize(14.5);
        m_editor->setTextMargins(0, 0);
        m_editor->setVisible(false);
        m_editor->onAccepted = [this] { commit(); };
        m_editor->onEditingFinished = [this] { commit(); };
    }
    bool acceptsPointer() const override { return true; }
    SizeF sizeHint() const override { return {0, kRowHeight}; }

protected:
    void layout() override
    {
        const RectF rect = localRect();
        m_text->setGeometry({36, 0, std::max(0.0, rect.width - 36), rect.height});
        m_editor->setGeometry({34, (rect.height - 28) / 2, std::max(0.0, rect.width - 34), 28});
        if (m_startEmpty && !m_editing) {
            m_startEmpty = false;
            begin(true);
        }
    }
    void paint(Painter& painter) override
    {
        const auto& theme = ui::Theme::current();
        const RectF rect = localRect();
        const double side = 20;
        const RectF box {4, (rect.height - side) / 2, side, side};
        if (m_done) {
            painter.fillEllipse(box, theme.highlight);
            glyphs::draw(painter, "check", {box.x + 4, box.y + 4, side - 8, side - 8},
                         Color{255, 255, 255, 255}, 2.0);
        } else {
            painter.strokeRoundedRect(box, side / 2, theme.text.withAlpha(isHovered() ? 0.34 : 0.2), 1);
        }
    }
    void hoverChanged() override { requestPaint(); }
    void pointerPress(const ui::PointerEvent& event) override
    {
        const RectF box {2, (localRect().height - 28) / 2, 24, 28};
        if (box.contains(event.position)) {
            m_owner.toggleItem(m_listId, m_section, m_item);
            return;
        }
        if (event.clickCount >= 2)
            begin(false);
    }

private:
    static std::string labelText(const Item& item)
    {
        return item.emoji.empty() ? item.title : item.emoji + "   " + item.title;
    }
    void begin(bool fresh)
    {
        const Item* data = m_owner.itemAt(m_listId, m_section, m_item);
        m_before = data ? data->title : std::string();
        if (!fresh)
            m_editor->setText(m_before);
        m_text->setVisible(false);
        m_editor->setVisible(true);
        m_editor->setFocus();
        m_editor->selectAll();
        m_editing = true;
    }
    void commit()
    {
        if (!m_editing)
            return;
        m_editing = false;
        const std::string value = m_editor->text();
        m_editor->setVisible(false);
        m_text->setVisible(true);
        if (value.empty() && m_before.empty()) {
            m_owner.removeItem(m_listId, m_section, m_item);
            return;
        }
        if (value != m_before)
            m_owner.renameItem(m_listId, m_section, m_item, value);
    }

    RemindersWindow& m_owner;
    std::string m_listId;
    int m_section;
    int m_item;
    bool m_done;
    bool m_startEmpty;
    bool m_editing = false;
    std::string m_before;
    Label* m_text = nullptr;
    ui::TextField* m_editor = nullptr;
};

// A section of the page: a bold name, a chevron, a hairline, its rows, and the
// empty circle that adds another.
class SectionBlock : public ui::View
{
public:
    struct RowRef {
        int section = 0;
        int item = 0;
    };

    SectionBlock(RemindersWindow& owner, std::string listId, std::string title,
                 std::vector<RowRef> rows, bool collapsed)
        : m_owner(owner)
        , m_listId(std::move(listId))
        , m_sectionName(std::move(title))
        , m_rows(std::move(rows))
        , m_collapsed(collapsed)
    {
        setName("section");
        m_title = addChild<Label>(m_sectionName);
        m_title->setFontSize(18);
        m_title->setWeight(600);
        m_title->setElide(Label::Elide::Right);
        m_title->setColor(ui::ColorRecipe{ui::Theme::current().text});
        for (const RowRef& row : m_rows) {
            const Item* data = m_owner.itemAt(m_listId, row.section, row.item);
            if (!data)
                continue;
            m_items.push_back(addChild<ItemRow>(m_owner, m_listId, row.section, row.item, *data));
        }
        updateVisibility();
    }

    bool acceptsPointer() const override { return true; }
    std::function<void(bool)> onCollapsed;
    double heightForWidth(double) const override
    {
        if (m_collapsed)
            return kSectionHeader + 12;
        return kSectionHeader + 12 + double(m_rows.size()) * kRowHeight + kRowHeight + 14;
    }

protected:
    void layout() override
    {
        const RectF rect = localRect();
        m_title->setGeometry({0, 0, std::max(0.0, rect.width - 30), kSectionHeader});
        double y = kSectionHeader + 12;
        for (ItemRow* item : m_items) {
            item->setGeometry({0, y, rect.width, kRowHeight});
            y += kRowHeight;
        }
    }
    void paint(Painter& painter) override
    {
        const auto& theme = ui::Theme::current();
        const RectF rect = localRect();
        painter.drawHorizontalLine(0, kSectionHeader + 4, rect.width, theme.text.withAlpha(0.09), 1);
        const double side = 16;
        const RectF chevron {rect.width - side - 2, 8, side, side};
        if (m_collapsed) {
            painter.save();
            painter.rotate(180, {chevron.x + side / 2, chevron.y + side / 2});
            glyphs::draw(painter, "chevron-down", chevron, theme.text.withAlpha(0.42), 1.8);
            painter.restore();
        } else {
            glyphs::draw(painter, "chevron-down", chevron, theme.text.withAlpha(0.42), 1.8);
        }
        if (m_collapsed)
            return;
        // The empty circle under the last row: add another reminder here.
        const double addTop = kSectionHeader + 12 + double(m_rows.size()) * kRowHeight;
        const RectF box {4, addTop + (kRowHeight - 20) / 2, 20, 20};
        const Color ink = theme.text.withAlpha(isHovered() ? 0.34 : 0.16);
        painter.strokeRoundedRect(box, 10, ink, 1);
    }
    void hoverChanged() override { requestPaint(); }
    void pointerRelease(const ui::PointerEvent& event) override
    {
        if (event.position.y <= kSectionHeader) {
            m_collapsed = !m_collapsed;
            updateVisibility();
            requestLayout();
            if (onCollapsed)
                onCollapsed(m_collapsed);
            return;
        }
        const double addTop = kSectionHeader + 12 + double(m_rows.size()) * kRowHeight;
        if (event.position.y >= addTop)
            m_owner.addItem(m_listId, m_sectionName);
    }

private:
    void updateVisibility()
    {
        for (ItemRow* item : m_items)
            item->setVisible(!m_collapsed);
    }

    RemindersWindow& m_owner;
    std::string m_listId;
    std::string m_sectionName;
    std::vector<RowRef> m_rows;
    std::vector<ItemRow*> m_items;
    bool m_collapsed;
    Label* m_title = nullptr;
};

class SidebarView : public ui::View
{
public:
    explicit SidebarView(RemindersWindow& owner)
        : m_owner(owner)
    {
        setName("reminders-sidebar");
    }

    void refresh()
    {
        while (!children().empty())
            takeChild(children().front().get());
        m_cards.clear();
        m_rows.clear();
        m_listsTitle = nullptr;

        const SmartCounts counts = m_owner.store().counts();
        auto* grid = addChild<ui::View>();
        grid->setName("smart-grid");
        for (const SmartInfo& info : kSmartInfo) {
            auto* card = grid->addChild<SmartCard>(info.smart, counts.of(info.smart));
            card->onClicked = [this, smart = info.smart] { m_owner.selectSmart(smart); };
            m_cards.push_back(card);
        }

        m_listsTitle = addChild<Label>("我的列表");
        m_listsTitle->setFontSize(12.5);
        m_listsTitle->setWeight(500);
        m_listsTitle->setColor(ui::ColorRecipe{ui::Theme::current().text.withAlpha(0.4)});

        for (const List& list : m_owner.store().lists()) {
            const bool current = m_owner.mode() == RemindersWindow::Mode::List && m_owner.listId() == list.id;
            auto* row = addChild<ListRow>(list, m_owner.store().open(list), current, isShared(list));
            row->onClicked = [this, id = list.id] { m_owner.selectList(id); };
            m_rows.push_back(row);
        }
        requestLayout();
    }

    double heightForWidth(double) const override { return contentHeight(); }
    SizeF sizeHint() const override { return {kSidebarWidth, contentHeight()}; }

protected:
    void layout() override
    {
        const RectF rect = localRect();
        const double column = (rect.width - 2 * kMargin - kCardGap) / 2;
        double y = 10;
        if (!m_cards.empty()) {
            ui::View* grid = m_cards.front()->parent();
            grid->setGeometry({kMargin, y, rect.width - 2 * kMargin, 3 * kCardHeight + 2 * kCardGap});
            for (size_t i = 0; i < m_cards.size(); ++i) {
                const int columnIndex = int(i % 2);
                const int rowIndex = int(i / 2);
                m_cards[i]->setGeometry({columnIndex * (column + kCardGap),
                                         rowIndex * (kCardHeight + kCardGap), column, kCardHeight});
            }
            y += 3 * kCardHeight + 2 * kCardGap;
        }
        y += 18;
        if (m_listsTitle) {
            m_listsTitle->setGeometry({kMargin + 6, y, rect.width - 2 * kMargin, 18});
            y += 25;
        }
        for (ListRow* row : m_rows) {
            row->setGeometry({kMargin - 4, y, rect.width - 2 * kMargin + 8, kListRowHeight});
            y += kListRowHeight;
        }
    }

private:
    double contentHeight() const
    {
        double height = 10 + 3 * kCardHeight + 2 * kCardGap;
        height += 18 + 25;
        height += double(m_rows.size()) * kListRowHeight;
        return height + 20;
    }

    RemindersWindow& m_owner;
    std::vector<SmartCard*> m_cards;
    std::vector<ListRow*> m_rows;
    Label* m_listsTitle = nullptr;
};

class DetailView : public ui::View
{
public:
    explicit DetailView(RemindersWindow& owner)
        : m_owner(owner)
    {
        setName("reminders-detail");
        m_title = addChild<Label>();
        m_title->setFontSize(33);
        m_title->setWeight(700);
        m_title->setElide(Label::Elide::Right);
        m_count = addChild<Label>();
        m_count->setFontSize(29);
        m_count->setWeight(600);
        m_count->setTextAlignment(Label::TextAlignment::Right);
        m_completed = addChild<LinkLabel>();
        m_completed->setFontSize(13);
        m_completed->setColor(ui::ColorRecipe{ui::Theme::current().text.withAlpha(0.4)});
        m_clear = addChild<LinkLabel>("· 清除");
        m_clear->setFontSize(13);
        m_clear->onClicked = [this] {
            m_owner.clearCompleted();
            m_owner.scheduleRefresh();
        };
        m_hide = addChild<LinkLabel>();
        m_hide->setFontSize(13);
        m_hide->setTextAlignment(Label::TextAlignment::Right);
        m_hide->onClicked = [this] {
            m_owner.toggleHideCompleted();
            m_owner.scheduleRefresh();
        };
    }

    void refresh()
    {
        std::vector<ui::View*> keep {m_title, m_count, m_completed, m_clear, m_hide};
        std::vector<ui::View*> drop;
        for (const auto& child : children())
            if (std::find(keep.begin(), keep.end(), child.get()) == keep.end())
                drop.push_back(child.get());
        for (ui::View* view : drop)
            takeChild(view);
        m_sections.clear();

        const Color accent = m_owner.accent();
        m_title->setText(m_owner.heading());
        m_title->setColor(ui::ColorRecipe{accent});
        m_count->setText(std::to_string(headingCount()));
        m_count->setColor(ui::ColorRecipe{accent});
        m_clear->setColor(ui::ColorRecipe{accent});
        m_hide->setColor(ui::ColorRecipe{accent});
        m_hide->setText(m_owner.hideCompleted() ? "显示" : "隐藏");
        m_completed->setText(std::to_string(completedCount()) + " 已完成");

        for (auto& entry : buildSections()) {
            SectionBlock* block = entry.second.release();
            addChild(std::unique_ptr<ui::View>(block));
            m_sections.push_back(block);
        }
        requestLayout();
        if (ui::View* host = parent())
            host->requestLayout();
    }

    double heightForWidth(double width) const override
    {
        double height = 118;
        for (const SectionBlock* section : m_sections)
            height += section->heightForWidth(std::max(0.0, width - 2 * kPageMargin));
        return height + 40;
    }
    SizeF sizeHint() const override { return {640, heightForWidth(640)}; }

protected:
    void layout() override
    {
        const RectF rect = localRect();
        const double width = std::max(0.0, rect.width - 2 * kPageMargin);
        double y = 26;
        m_title->setGeometry({kPageMargin, y, std::max(0.0, width - 96), 44});
        m_count->setGeometry({kPageMargin + width - 96, y, 96, 44});
        y += 44;
        m_completed->setGeometry({kPageMargin, y, 110, 22});
        m_clear->setGeometry({kPageMargin + 66, y, 70, 22});
        m_hide->setGeometry({kPageMargin + width - 60, y, 60, 22});
        y = 118;
        for (SectionBlock* section : m_sections) {
            const double height = section->heightForWidth(width);
            section->setGeometry({kPageMargin, y, width, height});
            y += height;
        }
    }

    void paint(Painter& painter) override
    {
        const auto& theme = ui::Theme::current();
        const RectF rect = localRect();
        painter.drawHorizontalLine(kPageMargin, 100, std::max(0.0, rect.width - 2 * kPageMargin),
                                   theme.text.withAlpha(0.09), 1);
    }

private:
    using BlockEntry = std::pair<std::string, std::unique_ptr<SectionBlock>>;

    int headingCount() const
    {
        if (m_owner.mode() == RemindersWindow::Mode::Smart)
            return m_owner.store().counts().of(m_owner.smart());
        const List* list = m_owner.store().list(m_owner.listId());
        return list ? m_owner.store().open(*list) : 0;
    }
    int completedCount() const
    {
        if (m_owner.mode() == RemindersWindow::Mode::Smart)
            return m_owner.smart() == Smart::Completed
                ? m_owner.store().counts().completed
                : 0;
        const List* list = m_owner.store().list(m_owner.listId());
        return list ? m_owner.store().completed(*list) : 0;
    }

    std::vector<BlockEntry> buildSections()
    {
        const std::string needle = lowered(m_owner.search());
        const bool hideDone = m_owner.hideCompleted();
        std::vector<BlockEntry> blocks;

        if (m_owner.mode() == RemindersWindow::Mode::List) {
            const List* list = m_owner.store().list(m_owner.listId());
            if (!list)
                return blocks;
            for (size_t s = 0; s < list->sections.size(); ++s) {
                const Section& section = list->sections[s];
                std::vector<SectionBlock::RowRef> rows;
                for (size_t i = 0; i < section.items.size(); ++i) {
                    const Item& item = section.items[i];
                    if (hideDone && item.done)
                        continue;
                    if (!matches(needle, item.title))
                        continue;
                    rows.push_back({int(s), int(i)});
                }
                if (rows.empty())
                    continue;
                const std::string key = list->id + "/" + std::to_string(s);
                blocks.push_back({key, std::make_unique<SectionBlock>(
                                            m_owner, list->id, section.name, std::move(rows),
                                            m_collapsed[key])});
            }
            return blocks;
        }

        // A smart card: one block per list the matches come from, named after
        // it when it holds a single section, so the page still reads in parts.
        std::map<std::string, std::vector<SectionBlock::RowRef>> grouped;
        std::map<std::string, std::string> titles;
        std::map<std::string, const List*> owners;
        for (const Store::Entry& entry : m_owner.store().entries(m_owner.smart())) {
            if (hideDone && entry.item->done)
                continue;
            if (!matches(needle, entry.item->title))
                continue;
            const Section* base = entry.section;
            const List* list = entry.list;
            const size_t sectionIndex = size_t(base - list->sections.data());
            const size_t itemIndex = size_t(entry.item - base->items.data());
            const std::string key = list->id + "/" + std::to_string(sectionIndex);
            grouped[key].push_back({int(sectionIndex), int(itemIndex)});
            owners[key] = list;
            titles[key] = list->sections.size() > 1 ? list->name + " · " + base->name : list->name;
        }
        for (auto& [key, rows] : grouped) {
            const List* list = owners[key];
            blocks.push_back({key, std::make_unique<SectionBlock>(
                                        m_owner, list->id, titles[key], std::move(rows),
                                        m_collapsed[key])});
        }
        return blocks;
    }

    RemindersWindow& m_owner;
    Label* m_title = nullptr;
    Label* m_count = nullptr;
    Label* m_completed = nullptr;
    LinkLabel* m_clear = nullptr;
    LinkLabel* m_hide = nullptr;
    std::vector<SectionBlock*> m_sections;
    std::map<std::string, bool> m_collapsed;
};

class HeaderBar : public ui::View
{
public:
    explicit HeaderBar(RemindersWindow& owner)
        : m_owner(owner)
    {
        setName("reminders-header");
        m_title = addChild<Label>("提醒事项");
        m_title->setFontSize(13.5);
        m_title->setWeight(600);
        m_title->setColor(ui::ColorRecipe{ui::Theme::current().text.withAlpha(0.72)});

        for (const char* glyph : {"gear", "share", "sort", "plus"}) {
            auto* button = addChild<GlyphButton>(glyph, 16);
            m_buttons.push_back(button);
        }
        m_search = addChild<ui::TextField>();
        m_search->setFrameVisible(false);
        m_search->setPlaceholder("搜索");
        m_search->setFontSize(13);
        m_search->setTextMargins(24, 0);
        m_search->onTextChanged = [this] { m_owner.setSearch(m_search->text()); };
        m_buttons[3]->onClicked = [this] { m_owner.addItemToCurrent(); };
    }

    void setSearchText(const std::string& text)
    {
        if (m_search->text() == text)
            return;
        m_search->setText(text);
    }

    SizeF sizeHint() const override { return {0, kHeaderHeight}; }

protected:
    void layout() override
    {
        const RectF rect = localRect();
        m_title->setGeometry({18, 0, 140, rect.height});
        const double pillWidth = 196;
        const double pillHeight = 30;
        m_pill = {rect.width - 16 - pillWidth, (rect.height - pillHeight) / 2, pillWidth, pillHeight};
        double x = m_pill.x - 5;
        for (auto it = m_buttons.rbegin(); it != m_buttons.rend(); ++it) {
            x -= 28;
            (*it)->setGeometry({x, (rect.height - 28) / 2, 28, 28});
            x -= 2;
        }
        m_search->setGeometry({m_pill.x + 8, m_pill.y, m_pill.width - 16, m_pill.height});
    }
    void paint(Painter& painter) override
    {
        const auto& theme = ui::Theme::current();
        painter.fillRoundedRect(m_pill, m_pill.height / 2, theme.text.withAlpha(0.055));
        glyphs::draw(painter, "search", {m_pill.x + 7, m_pill.y + 8, 14, 14},
                     theme.text.withAlpha(0.42), 1.6);
    }

private:
    RemindersWindow& m_owner;
    Label* m_title = nullptr;
    std::vector<GlyphButton*> m_buttons;
    ui::TextField* m_search = nullptr;
    RectF m_pill;
};

class Root : public ui::View
{
public:
    explicit Root(RemindersWindow& owner)
        : m_owner(owner)
    {
        setName("reminders-root");
    }

    void build()
    {
        auto header = std::make_unique<ui::WindowHeader>(kHeaderHeight);
        header->setMinimizeVisible(true);
        header->setMaximizeVisible(true);
        header->setCloseVisible(true);
        header->setButtonMargin(4);
        header->setButtonsCentered(true);
        auto bar = std::make_unique<HeaderBar>(m_owner);
        m_headerBar = bar.get();
        header->setContentView(std::move(bar));
        m_header = header.get();
        addChild(std::move(header));

        m_sidebarScroll = addChild<ScrollView>();
        m_sidebarScroll->setName("sidebar-scroll");
        m_sidebarScroll->setScrollDirections(false, true);
        m_sidebarScroll->setContentView(std::make_unique<SidebarView>(m_owner));
        m_sidebar = static_cast<SidebarView*>(m_sidebarScroll->contentView());

        m_detailScroll = addChild<ScrollView>();
        m_detailScroll->setName("detail-scroll");
        m_detailScroll->setScrollDirections(false, true);
        m_detailScroll->setContentView(std::make_unique<DetailView>(m_owner));
        m_detail = static_cast<DetailView*>(m_detailScroll->contentView());

        m_owner.m_sidebar = m_sidebar;
        m_owner.m_detail = m_detail;
        m_sidebar->refresh();
        m_detail->refresh();
    }

    void refreshPanes()
    {
        if (m_sidebar)
            m_sidebar->refresh();
        if (m_detail)
            m_detail->refresh();
    }

    void setSearchText(const std::string& text)
    {
        if (m_headerBar)
            m_headerBar->setSearchText(text);
    }

    SidebarView* sidebar() const { return m_sidebar; }
    DetailView* detail() const { return m_detail; }

protected:
    void layout() override
    {
        const RectF rect = localRect();
        if (m_header)
            m_header->setGeometry({0, 0, rect.width, kHeaderHeight});
        const double body = std::max(0.0, rect.height - kHeaderHeight);
        if (m_sidebarScroll)
            m_sidebarScroll->setGeometry({0, kHeaderHeight, kSidebarWidth, body});
        if (m_detailScroll)
            m_detailScroll->setGeometry({kSidebarWidth, kHeaderHeight, std::max(0.0, rect.width - kSidebarWidth),
                                         body});
    }
    void paint(Painter& painter) override
    {
        const auto& theme = ui::Theme::current();
        const RectF rect = localRect();
        painter.fillRect({0, kHeaderHeight, kSidebarWidth, rect.height - kHeaderHeight},
                         theme.secondBackground);
        painter.drawVerticalLine(kSidebarWidth, kHeaderHeight, rect.height - kHeaderHeight,
                                 theme.text.withAlpha(0.09), 1);
    }

private:
    RemindersWindow& m_owner;
    ui::WindowHeader* m_header = nullptr;
    HeaderBar* m_headerBar = nullptr;
    ScrollView* m_sidebarScroll = nullptr;
    ScrollView* m_detailScroll = nullptr;
    SidebarView* m_sidebar = nullptr;
    DetailView* m_detail = nullptr;
};

// ---- the window -------------------------------------------------------

RemindersWindow::RemindersWindow()
    : m_store(std::make_unique<Store>(Store::load()))
    , m_window(std::make_unique<ui::Window>())
{
    const auto& theme = ui::Theme::current();
    m_window->setTitle("提醒事项");
    m_window->setMinimumSize({880, 560});
    m_window->resize({1060, 840});
    m_window->setBackgroundColor(theme.background);

    if (const List* first = m_store->lists().empty() ? nullptr : &m_store->lists().front())
        m_listId = first->id;

    auto root = std::make_unique<Root>(*this);
    m_root = root.get();
    m_headerBar = nullptr;
    m_window->setContentView(std::move(root));
    m_root->build();

    m_window->onCloseRequested = [this] { ui::Application::instance()->quit(); };
}

RemindersWindow::~RemindersWindow() = default;

void RemindersWindow::show() { m_window->show(); }

ui::Window& RemindersWindow::window() { return *m_window; }

std::string RemindersWindow::heading() const
{
    if (m_mode == Mode::Smart)
        return smartInfo(m_smart).label;
    const List* list = m_store->list(m_listId);
    return list ? list->name : std::string();
}

ui::Color RemindersWindow::accent() const
{
    if (m_mode == Mode::Smart)
        return Color::rgb(smartInfo(m_smart).color);
    const List* list = m_store->list(m_listId);
    return list ? listColor(*list) : kSelection;
}

const Item* RemindersWindow::itemAt(const std::string& listId, int section, int item) const
{
    const List* list = m_store->list(listId);
    if (!list || section < 0 || size_t(section) >= list->sections.size())
        return nullptr;
    const auto& items = list->sections[size_t(section)].items;
    if (item < 0 || size_t(item) >= items.size())
        return nullptr;
    return &items[size_t(item)];
}

void RemindersWindow::selectList(const std::string& id)
{
    if (m_mode == Mode::List && m_listId == id)
        return;
    m_mode = Mode::List;
    m_listId = id;
    m_search.clear();
    m_root->setSearchText({});
    refresh();
}

void RemindersWindow::selectSmart(Smart smart)
{
    m_mode = Mode::Smart;
    m_smart = smart;
    m_search.clear();
    m_root->setSearchText({});
    refresh();
}

void RemindersWindow::setSearch(const std::string& text)
{
    if (m_search == text)
        return;
    m_search = text;
    if (m_detail)
        m_detail->refresh();
}

void RemindersWindow::toggleHideCompleted()
{
    m_hideCompleted = !m_hideCompleted;
    if (m_detail)
        m_detail->refresh();
}

void RemindersWindow::toggleItem(const std::string& listId, int section, int item)
{
    const Item* data = itemAt(listId, section, item);
    if (!data)
        return;
    m_store->setDone(listId, section, item, !data->done);
    m_store->save();
    scheduleRefresh();
}

void RemindersWindow::addItem(const std::string& listId, const std::string& section)
{
    m_store->addItem(listId, section, std::string());
    m_store->save();
    scheduleRefresh();
}

void RemindersWindow::addItemToCurrent()
{
    if (m_mode == Mode::List) {
        const List* list = m_store->list(m_listId);
        if (list && !list->sections.empty())
            addItem(list->id, list->sections.front().name);
        return;
    }
    const std::vector<Store::Entry> entries = m_store->entries(m_smart);
    if (!entries.empty())
        addItem(entries.front().list->id, entries.front().section->name);
}

void RemindersWindow::renameItem(const std::string& listId, int section, int item,
                                 const std::string& title)
{
    List* list = m_store->list(listId);
    if (!list || section < 0 || size_t(section) >= list->sections.size())
        return;
    auto& items = list->sections[size_t(section)].items;
    if (item < 0 || size_t(item) >= items.size())
        return;
    items[size_t(item)].title = title;
    m_store->save();
    scheduleRefresh();
}

void RemindersWindow::removeItem(const std::string& listId, int section, int item)
{
    List* list = m_store->list(listId);
    if (!list || section < 0 || size_t(section) >= list->sections.size())
        return;
    auto& items = list->sections[size_t(section)].items;
    if (item < 0 || size_t(item) >= items.size())
        return;
    items.erase(items.begin() + item);
    m_store->save();
    scheduleRefresh();
}

void RemindersWindow::clearCompleted()
{
    if (m_mode != Mode::List)
        return;
    m_store->clearCompleted(m_listId);
    m_store->save();
}

void RemindersWindow::refresh()
{
    if (m_root)
        m_root->refreshPanes();
}

void RemindersWindow::scheduleRefresh()
{
    base::EventLoop* loop = base::EventLoop::current();
    if (!loop) {
        refresh();
        return;
    }
    loop->post([this] { refresh(); });
}

} // namespace Reminders
