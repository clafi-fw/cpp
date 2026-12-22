module SeeDocs_App.Ui.PageView;

import SeeDocs_App.Ui.ArticleEditor;
import SeeDocs_App.Ui.Editing;
import SeeDocs_App.Edits;
import SeeDocs_App.Ui.ExternalEditors;
import SeeDocs_App.Ui.Icons;
import SeeDocs_App.Ui.PageText;
import SeeDocs_App.Pages;
import SeeDocs_App.Surface;

import ClaFiApps.BasesTree;

import ClaFi.Browser.Actions;

import ClaFi.Controls.Button;
import ClaFi.Controls.Expander;
import ClaFi.Controls.Grids;
import ClaFi.Controls.Menu;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBar;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.Tree;
import ClaFi.Controls.Base.ExpanderBase;
import ClaFi.Controls.Base.SliderBase;
import ClaFi.Controls.Base.StackBase;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Url;

import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    namespace
    {
        [[nodiscard]] ClaFiApps::BaseNodes baseCrumbs(const BaseNodes& bases,
            const StyleSheet& styles, ColorCodes<std::wstring>& colors)
        {
            ClaFiApps::BaseNodes crumbs{};
            crumbs.reserve(bases.size());
            for (const BaseNode& base : bases)
            {
                ClaFiApps::BaseNode& crumb = crumbs.emplace_back();
                crumb.text = Text{ styles };
                if (base.repeated)
                    writeRuns(crumb.text, base.text, colors.colorOf(base.spelling));
                else
                    writeRuns(crumb.text, base.text);
                for (const Type* type : base.derived)
                {
                    crumb.derived.push_back({
                        .name = type->name,
                        .target = typeLink(*type),
                        .drawIcon = [icon = rowIconOf(*type)](DrawIconEvent& event) {
                            drawRowIcon(event, icon);
                        },
                        .current = type == base.from
                    });
                }
                crumb.bases = baseCrumbs(base.bases, styles, colors);
                crumb.basesLeftOut = base.basesLeftOut;
            }
            return crumbs;
        }

        // Whether a page built again can take the controls of the one shown: the same sections,
        // the same rows in the same groups, and a footnote and a hint's comment where there were.

        [[nodiscard]] bool sameShape(const TypeTreeNodes& left, const TypeTreeNodes& right)
        {
            if (left.size() != right.size())
                return false;
            for (std::size_t i = 0; i != left.size(); ++i)
            {
                if (left[i].type != right[i].type)
                    return false;
                if (!sameShape(left[i].children, right[i].children))
                    return false;
            }
            return true;
        }

        // A hint running over the empty cells before it was given its cells as the row was built.
        [[nodiscard]] bool sameCellsEmpty(const TableRow& left, const TableRow& right)
        {
            for (std::size_t i = 0; i != left.cells.size(); ++i)
            {
                if (left.cells[i].empty() != right.cells[i].empty())
                    return false;
            }
            return true;
        }

        [[nodiscard]] bool sameShape(const TableRow& left, const TableRow& right)
        {
            return left.cells.size() == right.cells.size()
                && sameCellsEmpty(left, right)
                && left.type == right.type
                && left.pageKind == right.pageKind
                && left.tooltip.empty() == right.tooltip.empty()
                && left.excerpt.has_value() == right.excerpt.has_value()
                && left.site.has_value() == right.site.has_value()
                && left.command.has_value() == right.command.has_value();
        }

        [[nodiscard]] bool sameShape(const TableGroup& left, const TableGroup& right)
        {
            const bool counts = left.rows.size() == right.rows.size()
                && left.groups.size() == right.groups.size()
                && left.label.empty() == right.label.empty()
                && left.placement == right.placement;
            if (!counts)
                return false;
            for (std::size_t i = 0; i != left.rows.size(); ++i)
            {
                if (!sameShape(left.rows[i], right.rows[i]))
                    return false;
            }
            for (std::size_t i = 0; i != left.groups.size(); ++i)
            {
                if (!sameShape(left.groups[i], right.groups[i]))
                    return false;
            }
            return true;
        }

        [[nodiscard]] bool sameShape(const Section& left, const Section& right)
        {
            const Table& leftTable = left.table;
            const Table& rightTable = right.table;
            const bool counts = left.kind == right.kind
                && leftTable.columns.size() == rightTable.columns.size()
                && leftTable.groupColumn == rightTable.groupColumn
                && leftTable.hintTakesEmptyCells == rightTable.hintTakesEmptyCells
                && leftTable.header == rightTable.header
                && leftTable.groups.size() == rightTable.groups.size()
                && left.signatures.size() == right.signatures.size();
            if (!counts || !sameShape(left.typeTreeRoots, right.typeTreeRoots))
                return false;
            for (std::size_t i = 0; i != leftTable.groups.size(); ++i)
            {
                if (!sameShape(leftTable.groups[i], rightTable.groups[i]))
                    return false;
            }
            for (std::size_t i = 0; i != left.signatures.size(); ++i)
            {
                const Signature& leftSignature = left.signatures[i];
                const Signature& rightSignature = right.signatures[i];
                if (leftSignature.lead.empty() != rightSignature.lead.empty())
                    return false;
                if (leftSignature.excerpt.has_value() != rightSignature.excerpt.has_value())
                    return false;
                if (leftSignature.site.has_value() != rightSignature.site.has_value())
                    return false;
            }
            return true;
        }

        [[nodiscard]] bool sameShape(const Facts& left, const Facts& right)
        {
            if (left.size() != right.size())
                return false;
            for (std::size_t i = 0; i != left.size(); ++i)
            {
                if (left[i].source.has_value() != right[i].source.has_value())
                    return false;
                if (left[i].folder.has_value() != right[i].folder.has_value())
                    return false;
                if (left[i].fullValue.empty() != right[i].fullValue.empty())
                    return false;
            }
            return true;
        }

        [[nodiscard]] bool takesButton(const Fact& fact)
        {
            return fact.source.has_value() || fact.folder.has_value();
        }

        [[nodiscard]] bool sameShape(const Page& left, const Page& right)
        {
            const bool counts = left.lead.empty() == right.lead.empty()
                && left.leadSite.has_value() == right.leadSite.has_value()
                && sameShape(left.facts, right.facts)
                && left.sections.size() == right.sections.size()
                && left.titleCommands.size() == right.titleCommands.size()
                && left.commands.size() == right.commands.size();
            if (!counts)
                return false;
            for (std::size_t i = 0; i != left.sections.size(); ++i)
            {
                if (!sameShape(left.sections[i], right.sections[i]))
                    return false;
            }
            return true;
        }

        // A page of the same shape moved into the one shown object by object, so a control
        // holding a reference into the page shown reads the new words through it.

        void moveWords(TypeTreeNodes& to, TypeTreeNodes& from)
        {
            for (std::size_t i = 0; i != to.size(); ++i)
            {
                to[i].text = std::move(from[i].text);
                moveWords(to[i].children, from[i].children);
            }
        }

        void moveWords(TableGroup& to, TableGroup& from)
        {
            to.label = std::move(from.label);
            to.tooltip = std::move(from.tooltip);
            to.footnoteHome = std::move(from.footnoteHome);
            for (std::size_t i = 0; i != to.rows.size(); ++i)
                to.rows[i] = std::move(from.rows[i]);
            for (std::size_t i = 0; i != to.groups.size(); ++i)
                moveWords(to.groups[i], from.groups[i]);
        }

        void moveWords(Section& to, Section& from)
        {
            to.heading = std::move(from.heading);
            to.tooltip = std::move(from.tooltip);
            to.tooltipFile = std::move(from.tooltipFile);
            to.excerpt = std::move(from.excerpt);
            moveWords(to.typeTreeRoots, from.typeTreeRoots);
            to.treeOpen = from.treeOpen;
            to.table.columns = std::move(from.table.columns);
            for (std::size_t i = 0; i != to.table.groups.size(); ++i)
                moveWords(to.table.groups[i], from.table.groups[i]);
            for (std::size_t i = 0; i != to.signatures.size(); ++i)
                to.signatures[i] = std::move(from.signatures[i]);
        }

        void moveWords(Page& to, Page& from)
        {
            to.kind = from.kind;
            to.surface = from.surface;
            to.type = from.type;
            to.scope = std::move(from.scope);
            to.title = std::move(from.title);
            to.badges = std::move(from.badges);
            to.titleLines = std::move(from.titleLines);
            to.bases = std::move(from.bases);
            to.lead = std::move(from.lead);
            to.leadSite = std::move(from.leadSite);
            for (std::size_t i = 0; i != to.facts.size(); ++i)
                to.facts[i] = std::move(from.facts[i]);
            for (std::size_t i = 0; i != to.sections.size(); ++i)
                moveWords(to.sections[i], from.sections[i]);
            to.footnoteHome = std::move(from.footnoteHome);
            for (std::size_t i = 0; i != to.titleCommands.size(); ++i)
                to.titleCommands[i] = std::move(from.titleCommands[i]);
            for (std::size_t i = 0; i != to.commands.size(); ++i)
                to.commands[i] = std::move(from.commands[i]);
        }

        // What stands where a hint can be typed in and the comment states none.
        [[nodiscard]] Runs noHintRuns()
        {
            return { Run{ .text = std::wstring{ k_noHint }, .style = RunStyle::Muted } };
        }

        // A hint the comment does not state is the box's placeholder, so typing starts on an
        // empty box.
        [[nodiscard]] PlaceholderText noHintText(const StyleSheet& styles)
        {
            PlaceholderText text{ styles };
            writeRuns(text, noHintRuns());
            return text;
        }

        // A page wears the mark its tree row does - a folder's the folder, a header's the
        // module's - and the root wears home's; a member's page and a list have none, as their
        // crumbs have none.
        [[nodiscard]] std::optional<RowIcon> rowIconFor(const PageKind kind, const Type* type)
        {
            switch (kind)
            {
                case PageKind::Projects:
                    return RowIcon::Home;
                case PageKind::Project:
                    return RowIcon::Project;
                case PageKind::Folder:
                    return RowIcon::Folder;
                case PageKind::Module:
                    return RowIcon::Module;
                case PageKind::Type:
                    if (type)
                        return rowIconOf(*type);
                    return std::nullopt;
                case PageKind::Search:
                    return RowIcon::Search;
                case PageKind::Options:
                    return RowIcon::Options;
                case PageKind::Sidebar:
                    return RowIcon::Sidebar;
                case PageKind::Category:
                    return RowIcon::Category;
                case PageKind::Content:
                    return RowIcon::Content;
                case PageKind::AllTheApis:
                    return RowIcon::AllTheApis;
                case PageKind::List:
                case PageKind::Member:
                    break;
            }
            return std::nullopt;
        }

        // A row wears its type's mark, or the mark of the page its first cell opens.
        [[nodiscard]] std::optional<RowIcon> rowIconFor(const TableRow& row)
        {
            if (row.type)
                return rowIconOf(*row.type);
            if (row.pageKind.has_value())
                return rowIconFor(*row.pageKind, nullptr);
            return std::nullopt;
        }

        // A command wears the mark of the page its link opens.
        [[nodiscard]] std::optional<RowIcon> rowIconFor(const Command& command)
        {
            if (command.pageKind.has_value())
                return rowIconFor(*command.pageKind, nullptr);
            return std::nullopt;
        }

        void drawCommandMark(DrawIconEvent& event, const CommandMark mark)
        {
            switch (mark)
            {
                case CommandMark::NewProject:
                    drawNewProjectIcon(event);
                    break;
                case CommandMark::Open:
                    drawOpenIcon(event);
                    break;
            }
        }

        // The runs' words as one, which anchors an item that has no name of its own.
        [[nodiscard]] std::wstring wordsOf(const Runs& runs)
        {
            std::wstring result;
            for (const Run& run : runs)
                result.append(run.text);
            return result;
        }

        // The name a row is anchored by: its own, else its first cell's words.
        [[nodiscard]] std::wstring anchorNameOf(const TableRow& row)
        {
            if (!row.anchor.empty())
                return row.anchor;
            return row.cells.empty() ? std::wstring{} : wordsOf(row.cells.front());
        }

        // An access label as an anchor is the word without its colon.
        [[nodiscard]] std::wstring labelNameOf(const Runs& heading)
        {
            std::wstring result = wordsOf(heading);
            if (result.ends_with(L':'))
                result.pop_back();
            return result;
        }
    }

    // PageLinkEvent

    PageLinkEvent::PageLinkEvent(std::wstring linkTarget, Control& linkSource)
        :
        ::ClaFi::Event{},
        target{ std::move(linkTarget) },
        source{ linkSource }
    {
    }

    // PageLinkTypeEvent

    PageLinkTypeEvent::PageLinkTypeEvent(std::wstring linkTarget)
        :
        ::ClaFi::Event{},
        target{ std::move(linkTarget) }
    {
    }

    // PageCommandEvent

    PageCommandEvent::PageCommandEvent(std::wstring commandTarget, const InputStamp clickStamp)
        :
        ::ClaFi::Event{},
        target{ std::move(commandTarget) },
        stamp{ clickStamp }
    {
    }

    // TableRowReorderEvent

    TableRowReorderEvent::TableRowReorderEvent(std::vector<std::wstring> rowTargets)
        :
        ::ClaFi::Event{},
        rowTargets{ std::move(rowTargets) }
    {
    }

    // PageSourceEvent

    PageSourceEvent::PageSourceEvent(const SourcePlace& sourcePlace)
        :
        ::ClaFi::Event{},
        source{ sourcePlace }
    {
    }

    // PageAnchorEvent

    PageAnchorEvent::PageAnchorEvent(std::wstring itemAnchor)
        :
        ::ClaFi::Event{},
        anchor{ std::move(itemAnchor) }
    {
    }

    // PageHead

    void PageHead::write(const Page& page, const StyleSheet& styles)
    {
        const std::optional<RowIcon> icon = rowIconFor(page.kind, page.type);
        Text title{ styles };
        writeIcon(title, icon);
        writeRuns(title, page.scope);
        title << page.title;
        Text head{ styles, StyledText{ TextStyles::Title, title } };
        if (!page.badges.empty())
            head << L"   " << StyledText{ TextStyles::SubBody, textOf(page.badges, styles) };
        for (const Runs& line : page.titleLines)
            head << k_endLine << TextIndent{ k_basesIndent } << textOf(line, styles);
        m_titleBox.text() = head;
        const float titleWordsStart = icon.has_value() ? k_titleIconSize + k_iconGap : 0.0f;
        m_titleCommandBar.setPadding(titleWordsStart, k_titleCommandsGap);
    }

    void PageHead::write(const std::optional<RowIcon> icon, const std::wstring_view title)
    {
        Text words{};
        writeIcon(words, icon);
        words << title;
        m_titleBox.text() = Text{ StyledText{ TextStyles::Title, words } };
        const float titleWordsStart = icon.has_value() ? k_titleIconSize + k_iconGap : 0.0f;
        m_titleCommandBar.setPadding(titleWordsStart, k_titleCommandsGap);
    }

    void PageHead::clear()
    {
        m_titleBox.text().clear();
    }

    void PageHead::writeIcon(Text& head, const std::optional<RowIcon> icon)
    {
        if (icon.has_value())
            head << titleIcon(*icon) << Space{ k_iconGap };
    }

    // PageView

    void PageView::setPageWriter(IPageWriter& writer)
    {
        m_pageWriter = &writer;
    }

    void PageView::show(Page page, const StyleSheet& styles)
    {
        clear();
        m_page = std::move(page);
        m_styles = &styles;
        addHead();
        addBaseClassTree();
        addLeadHint();
        addFacts();
        for (const Section& section : m_page.sections)
        {
            if (section.kind == SectionKind::Signature)
            {
                addSignatures(section);
                continue;
            }
            // A table with no heading is what the page is about, and its title already names it.
            if (section.kind == SectionKind::Table && section.heading.empty())
            {
                StackPanel& body = m_pageScrollBox.body().add<StackPanel>(
                    Orientation::Vertical,
                    Padding{ 0.0f },
                    Spacing{ 0.0f }
                );
                m_pageControls.push_back(&body);
                addTable(body, section.table);
                continue;
            }
            Expander& expander = addSection(section);
            switch (section.kind)
            {
                case SectionKind::Note:
                    addProse(expander, section);
                    break;
                case SectionKind::Tree:
                    addTypeTree(expander, section.typeTreeRoots, section.treeOpen);
                    break;
                case SectionKind::Table:
                    addTable(expander.createBody<StackPanel>(
                        Orientation::Vertical,
                        Padding{ 0.0f },
                        Spacing{ 0.0f }
                    ), section.table);
                    break;
                case SectionKind::Signature:
                    break;
            }
        }
        addCommands(m_pageHead.titleCommandBar(), m_page.titleCommands);
        addCommands(m_pageHead.commandBar(), m_page.commands);
        render();
        invalidateFormAlign();
        m_pageScrollBox.resetScrollPosition();
    }

    void PageView::showArticle(const std::filesystem::path& file, const StyleSheet& styles)
    {
        clear();
        m_page = {};
        m_page.kind = PageKind::Content;
        m_styles = &styles;
        m_pageHead.hide();
        Panel& header = m_headerStack.add<Panel>(Padding{ k_pagePadding, k_headPadding });
        m_pageControls.push_back(&header);
        m_pageControls.push_back(&addArticleEditor(m_pageScrollBox.body(), header, file, styles));
        invalidateFormAlign();
        m_pageScrollBox.resetScrollPosition();
    }

    // Nothing is deleted and nothing scrolls: every control stands where it stood, reading the
    // page it holds a reference into, and the boxes are written again.
    bool PageView::refresh(Page page)
    {
        if (!sameShape(m_page, page))
            return false;
        moveWords(m_page, page);
        render();
        invalidateFormAlign();
        return true;
    }

    void PageView::showText(const Text& text)
    {
        clear();
        m_pageHead.clear();
        m_page = {};
        m_styles = &StyleSheet::application();
        m_pageHead.hide();
        TextBox& box = addItemBox<TextBox>(m_pageScrollBox.body(), ReadOnly::Yes,
            EditModeSwitching::Yes);
        box.text() = text;
        m_pageControls.push_back(&box);
        invalidateFormAlign();
        m_pageScrollBox.resetScrollPosition();
    }

    // A fresh link reveals its item. Browser restores the saved viewport on a return visit.
    Control& PageView::showAnchor(const std::wstring_view anchor,
        const bool scrollToAnchor)
    {
        m_shownAnchor = m_targetsByAnchor.contains(anchor)
            ? std::wstring{ anchor } : std::wstring{};
        if (anchor.empty())
            return *this;
        for (const PageFootnote& footnote : m_footnotes)
        {
            TextBox& renderedTextBox = footnote.slot->renderedTextBox();
            if (renderedTextBox.goToAnchor(anchor))
                return renderedTextBox;
        }
        const TargetsByAnchor::const_iterator found = m_targetsByAnchor.find(anchor);
        if (found == m_targetsByAnchor.end())
            return *this;
        const AnchorTarget& named = found->second;
        if (!named.control && named.typeTreeNode)
            ensureTypeTreeRow(*named.typeTreeNode);
        if (!named.control)
            return *this;
        Control& item = *named.control;
        item.reveal(m_pageScrollBox.body());
        if (named.grid)
        {
            named.grid->selectCell(*named.row, named.grid->findColumnByTag(Tag{ 0 }),
                ScrollIntoView::No);
            m_anchoredGridRow = named.row;
        }
        else
        {
            m_pageScrollBox.body().setCurrentItem(item,
                scrollToAnchor ? ScrollIntoView::Yes : ScrollIntoView::No);
        }
        if (isFocused())
            item.trySetFocus();
        if (named.grid && scrollToAnchor)
            item.scrollIntoViewOnAlign();
        return item;
    }

    Control* PageView::anchorControl() const
    {
        const auto found = m_targetsByAnchor.find(m_shownAnchor);
        return found == m_targetsByAnchor.end() ? nullptr : found->second.control;
    }

    // A match whose section was shut since stands hidden, and is passed over.
    bool PageView::focusCurrentMatch() const
    {
        Control* holder = m_pageMatches.currentMatchControl();
        return holder && holder->trySetFocus(ScrollIntoView::Yes);
    }

    // A row in a section shut since, or in a group folded, stands hidden and is passed over.
    void PageView::focusContent()
    {
        if (focusCurrentMatch())
            return;
        for (Grids::Row* row : { m_anchoredGridRow, m_firstGridRow })
        {
            if (row && row->trySetFocus(ScrollIntoView::Yes))
                return;
        }
    }

    // The footnote showing the section in full comes first, then one naming where it stands.
    std::wstring PageView::anchorOf(const Reference& reference) const
    {
        const std::wstring shown = shownAnchorOf(reference);
        if (!shown.empty())
            return shown;
        for (const PageFootnote& footnote : m_footnotes)
        {
            const Reference& from = footnote.excerpt->from;
            const bool reaches = from.note == reference.note && from.anchor == reference.anchor;
            if (reaches && !footnote.anchor.empty())
                return footnote.anchor;
        }
        return {};
    }

    void PageView::clear()
    {
        m_editorCommandConnections.clear();
        for (Control* part : m_pageControls)
            part->deleteSelf();
        m_pageControls.clear();
        m_renderCallbacks.clear();
        m_footnotes.clear();
        m_targetsByAnchor.clear();
        m_anchorsByControl.clear();
        m_typeTreeRowsByNode.clear();
        m_firstGridRow = nullptr;
        m_anchoredGridRow = nullptr;
        m_shownAnchor.clear();
        m_draftSlotsByRow.clear();
        m_footnoteCount = 0;
        m_pendingAction = {};
    }

    void PageView::addHead()
    {
        m_pageHead.show();
        m_renderCallbacks.push_back([this]() {
            m_pageHead.write(m_page, *m_styles);
        });
    }

    // A class's bases as crumbs, first on the page under the title. **A crumb's page opens once
    // the press has unwound**: the page shown next builds the body again, and the crumb pressed -
    // or the one whose list is still closing - goes with it.
    void PageView::addBaseClassTree()
    {
        if (m_page.bases.empty())
            return;
        auto& tree = m_pageScrollBox.body().add<ClaFiApps::BasesTree>(k_titleIconSize);
        tree.onBaseLink([this, &tree](LinkClickEvent& event) {
            deferAction([this, &tree, target = event.target]() {
                requestLinkNavigation(target, tree);
            });
        });
        tree.onBaseLinkContextPopup([this](LinkContextPopupEvent& event) {
            showLinkMenu(event.sender(), event.target, event.popup);
        });
        m_pageControls.push_back(&tree);
        m_renderCallbacks.push_back([this, &tree]() {
            ColorCodes<std::wstring> colors{};
            tree.setBases(baseCrumbs(m_page.bases, *m_styles, colors), *m_styles);
        });
    }

    // A page with no hint has no box for one, unless a hint can be typed in there.
    void PageView::addLeadHint()
    {
        if (m_page.lead.empty() && !canWriteHint(m_page.leadSite))
            return;
        HintBox& box = addItemBox<HintBox>(
            m_pageScrollBox.body(),
            TextFormat{ TextStyles::SubTitle },
            noHintText(*m_styles)
        );
        connectLinks(box);
        connectHintBox(box, m_page.leadSite);
        m_pageControls.push_back(&box);
        anchorItem(std::wstring{ k_leadAnchor }, {}, box);
        m_renderCallbacks.push_back([this, &box]() {
            box.text() = textOf(m_page.lead, *m_styles);
        });
    }

    // The facts as a grid, the label muted. A fact naming a source or a folder has a button
    // opening it at its row's end; the words of a fact with none stand across the button's column.
    void PageView::addFacts()
    {
        if (m_page.facts.empty())
            return;
        Grids::Grid& grid = m_pageScrollBox.body().add<Grids::Grid>(
            Grids::GridLines::Horizontal,
            FocusPolicy::Parent
        );
        grid.columns().add(Tag{ k_factLabel }, TextFormat{ InkGrade::Muted });
        const bool opens = std::ranges::any_of(m_page.facts, takesButton);
        Grids::Column* buttonColumn = nullptr;
        if (opens)
        {
            Grids::Column& across = grid.columns().add(Tag{ k_factAcross },
                Grids::ColumnWidthMode::Fill);
            Grids::ColumnCollection& under = across.createSubColumns();
            under.add(Tag{ k_factValue }, Grids::ColumnWidthMode::Fill);
            buttonColumn = &under.add(Tag{ k_factButton });
        }
        else
        {
            grid.columns().add(Tag{ k_factValue }, Grids::ColumnWidthMode::Fill);
        }
        for (const Fact& fact : m_page.facts)
        {
            const bool hasButton = takesButton(fact);
            Grids::Row* made;
            if (hasButton)
            {
                Grids::RowContainer& container = grid.addControlRow();
                Button& button = container.addControl<Button>(*buttonColumn);
                if (fact.source.has_value())
                    connectSource(button, fact);
                else
                    connectFolder(button, fact);
                made = &container;
            }
            else
            {
                made = &grid.addRow();
            }
            Grids::Row& row = *made;
            if (!m_firstGridRow)
                m_firstGridRow = &row;
            anchorRow(fact.label, {}, grid, row);
            if (opens)
            {
                row.onCellContent([hasButton](Grids::CellContentEvent& event) {
                    const TagValue column = event.column().tag().value;
                    if (column == k_factAcross)
                        event.hasContent = !hasButton;
                    else if (column != k_factLabel)
                        event.hasContent = hasButton;
                });
            }
            row.onGetCellText([this, &fact](Grids::GetCellTextEvent& event) {
                event.text() = Text{ *m_styles };
                const TagValue column = event.column().tag().value;
                if (column == k_factLabel)
                    event.text() << fact.label;
                else if (column == k_factValue || column == k_factAcross)
                {
                    if (fact.file.empty() && !fact.folder)
                        writeRuns(event.text(), fact.value);
                    else
                    {
                        const auto& path = fact.folder ? *fact.folder : fact.file;
                        event.text() << appContext().fileLink(path, textOf(fact.value, *m_styles));
                    }
                }
            });
            if (!fact.fullValue.empty())
                connectFullValue(row, fact);
        }
        connectLinks(grid);
        m_pageControls.push_back(&grid);
    }

    // An expander in the page's look - the section's heading as its label, its count in the
    // label's tooltip - holding its body without room round it.
    Expander& PageView::addSection(const Section& section)
    {
        HeaderText header{
            *m_styles,
            StyledText{ TextStyles::Heading, textOf(section.heading, *m_styles) }
        };
        Expander& expander = m_pageScrollBox.body().add<Expander>(
            VerticalAlign::Top,
            k_expanderViewMode,
            Padding{ 0.0f },
            Spacing{ k_headerSpacing },
            std::move(header)
        );
        if (!section.tooltip.empty())
        {
            expander.header().onAdjustTooltip([this, &section](AdjustTooltipEvent& event) {
                if (section.tooltipFile.empty())
                {
                    event.text << section.tooltip;
                    return;
                }
                const std::wstring name = section.tooltipFile.filename().wstring();
                event.text << appContext().fileLink(section.tooltipFile, name)
                    << std::wstring_view{ section.tooltip }.substr(name.size());
            });
        }
        m_pageControls.push_back(&expander);
        anchorItem(wordsOf(section.heading), {}, expander.header());
        return expander;
    }

    void PageView::addProse(Expander& expander, const Section& section)
    {
        StackPanel& body = expander.createBody<StackPanel>(
            Orientation::Vertical,
            Padding{ 0.0f },
            Spacing{ 0.0f }
        );
        FootnoteSlot& slot = addFootnoteSlot(body, { .excerpt = &section.excerpt },
            Padding{ k_prosePadding });
        anchorItem(wordsOf(section.heading), {}, slot.renderedTextBox());
    }

    void PageView::addTypeTree(Expander& expander, const TypeTreeNodes& typeTreeNodes,
        const bool nodesOpen)
    {
        TreeView& tree = expander.createBody<TreeView>(
            Padding{ k_treePadding },
            HorizontalAlign::Left,
            FocusScope::No, // the page is the container; the rows are its items
            NavigationReach::No,
            MouseFocus::Parent
        );
        registerTypeTreeAnchors(typeTreeNodes, nullptr);
        addTypeTreeRows(tree, typeTreeNodes, nodesOpen);
    }

    // Use the type name as the anchor, falling back to the node text.
    void PageView::registerTypeTreeAnchors(const TypeTreeNodes& typeTreeNodes,
        const TypeTreeNode* parent)
    {
        for (const TypeTreeNode& typeTreeNode : typeTreeNodes)
        {
            std::wstring name = typeTreeNode.type ? typeTreeNode.type->name : std::wstring{};
            if (name.empty())
                name = wordsOf(typeTreeNode.text);
            const std::wstring anchor = uniqueAnchorName(std::move(name), {});
            m_targetsByAnchor.insert_or_assign(anchor, AnchorTarget{
                .control = nullptr,
                .grid = nullptr,
                .row = nullptr,
                .typeTreeNode = &typeTreeNode
            });
            m_typeTreeRowsByNode.insert_or_assign(&typeTreeNode, TypeTreeRow{
                .anchor = anchor,
                .parentTypeTreeNode = parent,
                .rowControl = nullptr,
                .treeNodeControl = nullptr
            });
            registerTypeTreeAnchors(typeTreeNode.children, &typeTreeNode);
        }
    }

    void PageView::registerTypeTreeRow(const TypeTreeNode& typeTreeNode, Control& row,
        Controls::TreeNode* node)
    {
        const TypeTreeRowsByNode::iterator found = m_typeTreeRowsByNode.find(&typeTreeNode);
        if (found == m_typeTreeRowsByNode.end())
            return;
        TypeTreeRow& typeTreeRow = found->second;
        typeTreeRow.rowControl = &row;
        typeTreeRow.treeNodeControl = node;
        m_browserPage.identifyHistoryControl(row, typeTreeRow.anchor);
        m_anchorsByControl.insert_or_assign(&row, typeTreeRow.anchor);
        const TargetsByAnchor::iterator anchored = m_targetsByAnchor.find(typeTreeRow.anchor);
        if (anchored != m_targetsByAnchor.end())
            anchored->second.control = &row;
    }

    // Root rows exist when the tree is created. Expanding a parent builds its child rows.
    Control* PageView::ensureTypeTreeRow(const TypeTreeNode& typeTreeNode)
    {
        const TypeTreeRowsByNode::iterator found = m_typeTreeRowsByNode.find(&typeTreeNode);
        if (found == m_typeTreeRowsByNode.end())
            return nullptr;
        if (found->second.rowControl || !found->second.parentTypeTreeNode)
            return found->second.rowControl;
        ensureTypeTreeRow(*found->second.parentTypeTreeNode);
        const TypeTreeRowsByNode::iterator parentFound =
            m_typeTreeRowsByNode.find(found->second.parentTypeTreeNode);
        if (parentFound == m_typeTreeRowsByNode.end() || !parentFound->second.treeNodeControl)
            return nullptr;
        parentFound->second.treeNodeControl->header().setExpanded(true);
        return found->second.rowControl;
    }

    // A row leads with the mark of the type's kind where it names one, and ends with its kind word.
    Text PageView::typeTreeRowText(const TypeTreeNode& typeTreeNode) const
    {
        Text text{ *m_styles };
        if (typeTreeNode.type)
            text << rowIcon(rowIconOf(*typeTreeNode.type)) << Space{ k_iconGap };
        writeRuns(text, typeTreeNode.text);
        if (typeTreeNode.type)
            writeRowKind(text, *typeTreeNode.type);
        return text;
    }

    HeaderText PageView::typeTreeHeaderText(const TypeTreeNode& typeTreeNode) const
    {
        HeaderText header{ *m_styles };
        header << typeTreeRowText(typeTreeNode);
        return header;
    }

    // The grid: the group column where the table names one, its own columns, the marks where
    // any row has a footnote and the buttons where any has a command, a header where the table
    // asks for one, and under it a slot per footnote. The hints are typed over where the page
    // writes its words back.
    void PageView::addTable(StackPanel& body, const Table& table)
    {
        Grids::Grid& grid = body.add<Grids::Grid>(
            Grids::GridLines::Horizontal,
            FocusPolicy::Parent,
            table.allowRowReordering ? ItemDragMode::ReorderSiblings : ItemDragMode::None
        );
        if (table.allowRowReordering)
        {
            grid.onItemReorder([this, &grid](ItemReorderEvent&) {
                reportTableRowOrder(grid);
            });
        }
        StackPanel& notes = body.add<StackPanel>(
            Orientation::Vertical,
            Padding{ 0.0f },
            Spacing{ k_footnoteGap }
        );
        if (!table.groupColumn.empty())
            grid.columns().add(Tag{ k_groupColumn }, Text{ *m_styles, table.groupColumn });
        const bool footnoted = hasFootnotes(table);
        const bool editable = std::ranges::any_of(table.groups, [this](const TableGroup& group) {
            return writesHints(group);
        });
        const bool spans = table.hintTakesEmptyCells;
        // A hint that runs over cells is written in a parent that would cover the marks too.
        const bool marksUnderHint = footnoted && !spans;
        const std::size_t lastColumn = table.columns.size() - 1;
        Grids::ColumnCollection* into = &grid.columns();
        TagValue hintColumn = k_noColumn;
        for (std::size_t i = 0; i != table.columns.size(); ++i)
        {
            const TableColumn& column = table.columns[i];
            const Grids::ColumnWidthMode width = column.fills
                ? Grids::ColumnWidthMode::Fill
                : Grids::ColumnWidthMode::FitContent;
            const Grids::MaxLines maxLines{ column.maxLines };
            Grids::ShowInHeader named = Grids::ShowInHeader::Yes;
            // A parent over this column and the ones after it, which a hint running over the
            // empty cells from here on is written in.
            if (spans && i != 0 && i != lastColumn)
            {
                Grids::Column& across = into->add(
                    Tag{ acrossColumn(i) },
                    Grids::ColumnWidthMode::Fill,
                    Grids::ShowInHeader::No,
                    editable ? EditorAccess::Editable : EditorAccess::ReadOnly
                );
                into = &across.createSubColumns();
            }
            // The last column's name stands over its cells and the marks.
            if (marksUnderHint && i == lastColumn)
            {
                Grids::Column& parent = into->add(Tag{ k_markParentColumn },
                    Text{ *m_styles, column.name }, width);
                into = &parent.createSubColumns();
                named = Grids::ShowInHeader::No;
            }
            EditorAccess cellAccess = EditorAccess::ReadOnly;
            if (column.hint && editable)
            {
                hintColumn = i;
                cellAccess = EditorAccess::Editable;
            }
            into->add(Tag{ i }, Text{ *m_styles, column.name }, width, maxLines, named, cellAccess);
        }
        if (footnoted)
        {
            Grids::ColumnCollection& marks = marksUnderHint ? *into : grid.columns();
            marks.add(Tag{ k_markColumn }, Grids::ShowInHeader::No);
        }
        Grids::Column* commandColumn = nullptr;
        if (hasCommands(table))
            commandColumn = &grid.columns().add(Tag{ k_commandColumn }, Grids::ShowInHeader::No);
        // A row fills neither the group column nor the parent over the marks, and a parent a hint
        // runs over only where it says so.
        grid.onCellContent([](Grids::CellContentEvent& event) {
            const TagValue column = event.column().tag().value;
            event.hasContent = column != k_groupColumn && column != k_markParentColumn
                && !isAcrossColumn(column);
        });
        if (table.header)
            grid.addHeader();

        PageFootnotes footnotes;
        for (const TableGroup& group : table.groups)
            addTableRows(grid, table, group, {}, notes, hintColumn, commandColumn, footnotes);
        const Padding footnotePadding{ k_prosePadding, k_footnotePadding };
        for (PageFootnote& footnote : footnotes)
            addFootnoteSlot(notes, std::move(footnote), footnotePadding);
        connectLinks(grid);
    }

    // The access label as code at the margin and, set in under it, each declaration in its inks
    // with its links, the hint under it, and the note the comment references after that. No
    // expander: the page is the declarations.
    void PageView::addSignatures(const Section& section)
    {
        StackPanel& block = m_pageScrollBox.body().add<StackPanel>(
            Orientation::Vertical,
            Padding{ 0.0f },
            Spacing{ k_signatureGap }
        );
        const bool labeled = !section.heading.empty();
        // Every box of the block is anchored by the label, numbered down the block.
        const std::wstring name = labeled
            ? labelNameOf(section.heading)
            : std::wstring{ k_signatureAnchor };
        if (labeled)
        {
            TextBox& label = addItemBox<TextBox>(block, ReadOnly::Yes, EditModeSwitching::Yes);
            anchorItem(name, {}, label);
            m_renderCallbacks.push_back([this, &label, &section]() {
                Text text{ *m_styles };
                writeSignature(text, section.heading, false, SourceLanguage::Cpp);
                label.text() = text;
            });
        }
        const float indentWidth = labeled ? k_signatureIndent : 0.0f;
        const Padding indent{ indentWidth, 0.0f };
        for (const Signature& signature : section.signatures)
        {
            StackPanel& entry = block.add<StackPanel>(
                Orientation::Vertical,
                indent,
                Spacing{ k_leadGap }
            );
            TextBox& code = addItemBox<TextBox>(entry, ReadOnly::Yes, EditModeSwitching::Yes);
            connectLinks(code);
            anchorItem(name, {}, code);
            m_renderCallbacks.push_back([this, &code, &signature]() {
                Text text{ *m_styles };
                writeSignature(text, signature.code, true, signature.language);
                code.text() = text;
            });
            if (!signature.lead.empty() || canWriteHint(signature.site))
            {
                HintBox& lead = addItemBox<HintBox>(entry, noHintText(*m_styles));
                connectLinks(lead);
                connectHintBox(lead, signature.site);
                anchorItem(name, {}, lead);
                m_renderCallbacks.push_back([this, &lead, &signature]() {
                    lead.text() = textOf(signature.lead, *m_styles);
                });
            }
            if (signature.excerpt.has_value())
            {
                FootnoteSlot& slot = addFootnoteSlot(entry, { .excerpt = &*signature.excerpt },
                    Padding{ 0.0f });
                anchorItem(name, {}, slot.renderedTextBox());
            }
        }
        m_pageControls.push_back(&block);
    }

    void PageView::addCommands(StackPanel& bar, const Commands& commands)
    {
        bar.setVisible(!commands.empty());
        for (const Command& command : commands)
        {
            Button& button = bar.add<Button>();
            configureCommandButton(button, command);
            m_pageControls.push_back(&button);
        }
    }

    // A labeled group stands beside its label in the group column, folding under it, or under
    // a held expander row of the label, where its links are followed as a cell's are; the groups
    // it holds follow its rows inside it, each under a label of its own. A row with a command is
    // one that holds a control, its button, in the column at the end.
    void PageView::addTableRows(Grids::GridBase& grid, const Table& table,
        const TableGroup& group, const std::wstring_view owner, StackPanel& notes,
        const TagValue hintColumn, Grids::Column* commandColumn, PageFootnotes& footnotes)
    {
        const bool beside = group.placement == LabelPlacement::Beside
            && !table.groupColumn.empty();
        const std::wstring_view rowsOwner = group.owner.empty() ? owner : group.owner;
        Grids::GridBase* target = &grid;
        if (!group.label.empty() && beside)
        {
            const Grids::Collapsible collapsible = group.folded
                ? Grids::Collapsible::Collapsed
                : Grids::Collapsible::Expanded;
            Grids::RowGroup& groupRow = grid.addGroup(collapsible);
            Grids::RowGroupSpan& span = groupRow.span();
            span.onCellContent([](Grids::CellContentEvent& event) {
                event.hasContent = event.column().tag() == k_groupColumn;
                event.stopPropagation();
            });
            span.onGetCellText([this, &group](Grids::GetCellTextEvent& event) {
                event.text() = Text{ *m_styles };
                writeLabel(event.text(), group);
            });
            if (!group.tooltip.empty())
            {
                const auto writeTooltip = [this, &group](Text& text) {
                    text = Text{ *m_styles };
                    writeRuns(text, group.tooltip);
                };
                span.onGetCellTooltip([writeTooltip](Grids::GetCellTooltipEvent& event) {
                    writeTooltip(event.text());
                });
                span.onGetLinkTooltip([writeTooltip](Grids::GetCellLinkTooltipEvent& event) {
                    writeTooltip(event.tooltip.text);
                });
            }
            target = &groupRow.body();
        }
        else if (!group.label.empty())
        {
            Grids::RowExpander& groupExpander = grid.addExpander();
            ExpanderHeader& header = groupExpander.header();
            header.setTextFormat(TextFormat{ TextStyles::SubSection });
            header.setVerticalTextAnchor(VerticalTextAnchor::Center);
            Text label{ *m_styles };
            writeLabel(label, group);
            header.setHeaderText(label);
            if (!group.tooltip.empty())
            {
                const auto writeTooltip = [this, &group](AdjustTooltipEvent& event) {
                    event.text = Text{ *m_styles };
                    writeRuns(event.text, group.tooltip);
                };
                header.onAdjustTooltip(writeTooltip);
                header.onGetLinkTooltip([writeTooltip](GetLinkTooltipEvent& event) {
                    writeTooltip(event.tooltip);
                });
            }
            connectLinks(header);
            if (group.folded)
                header.setExpanded(false);
            anchorItem(wordsOf(group.label), {}, header);
            target = &groupExpander.body();
        }
        for (const TableRow& row : group.rows)
        {
            std::optional<std::wstring> anchor;
            if (row.excerpt.has_value())
            {
                anchor = footnoteAnchor(++m_footnoteCount);
                footnotes.push_back({ .excerpt = &*row.excerpt, .anchor = *anchor, .row = &row });
            }
            Grids::Row* made;
            if (row.command.has_value() && commandColumn)
            {
                Grids::RowContainer& container = target->addControlRow();
                configureCommandButton(container.addControl<Button>(*commandColumn), *row.command);
                made = &container;
            }
            else
            {
                made = &target->addRow();
            }
            Grids::Row& gridRow = *made;
            // A carried row is told apart by the table row it was built from.
            if (table.allowRowReordering)
                gridRow.setTag(Tag{ &row });
            if (!m_firstGridRow)
                m_firstGridRow = &gridRow;
            anchorRow(anchorNameOf(row), rowsOwner, *target, gridRow);
            if (!row.tooltip.empty())
            {
                gridRow.onGetCellTooltip([this, &row](Grids::GetCellTooltipEvent& event) {
                    if (event.column().tag() != 0)
                        return;
                    event.text() = Text{ *m_styles };
                    writeSignature(event.text(), row.tooltip, false, row.language);
                });
            }
            // The mark previews its footnote over the row, as a link previews its anchor.
            if (anchor.has_value())
            {
                gridRow.onGetLinkTooltip([this, &row](Grids::GetCellLinkTooltipEvent& event) {
                    if (event.column().tag() != k_markColumn)
                    {
                        return;
                    }
                    event.tooltip.text = Text{ *m_styles };
                    event.tooltip.writePreview(textOf(row.excerpt->blocks, *m_styles));
                });
            }
            // **A hint running over the empty cells before it** is written in the parent over
            // them, and the cells under that parent are its.
            const TagValue spanColumn = hintSpanColumn(row, table.hintTakesEmptyCells);
            if (spanColumn != k_noColumn)
            {
                const std::size_t hintFrom = spanColumn - k_acrossColumn;
                gridRow.onCellContent([spanColumn, hintFrom](Grids::CellContentEvent& event) {
                    const TagValue column = event.column().tag().value;
                    if (isAcrossColumn(column))
                        event.hasContent = column == spanColumn;
                    else if (column >= hintFrom && column < k_acrossColumn)
                        event.hasContent = false;
                    else
                        return;
                    event.stopPropagation();
                });
            }
            // An empty hint cell that a hint can be typed in shows the placeholder.
            const TagValue placeholderColumn = canWriteHint(row.site) ? hintColumn : k_noColumn;
            gridRow.onGetCellText(
                [this, &row, anchor, spanColumn, placeholderColumn](
                    Grids::GetCellTextEvent& event) {
                    event.text() = Text{ *m_styles };
                    TagValue column = event.column().tag().value;
                    if (column == k_markColumn)
                    {
                        if (anchor.has_value())
                        {
                            event.text() << LinkText{
                                Url{ {}, *anchor }.str(),
                                ColoredText{ InkColor::Spot, k_mark }
                            };
                        }
                        return;
                    }
                    if (column == spanColumn)
                        column = row.cells.size() - 1;
                    if (column >= row.cells.size())
                        return;
                    if (column == 0)
                    {
                        const std::optional<RowIcon> icon = rowIconFor(row);
                        if (icon.has_value())
                            event.text() << rowIcon(*icon) << k_cellIconGap;
                    }
                    if (column == placeholderColumn && row.cells[column].empty())
                        writeRuns(event.text(), noHintRuns());
                    else
                        writeRuns(event.text(), row.cells[column]);
                    // A qualifier stands at its cell's end, as a tree row's kind word does.
                    if (column < row.qualifiers.size() && !row.qualifiers[column].empty())
                    {
                        event.text() << FlexSpace{ k_kindGap };
                        event.text() << StyledText{
                            TextStyles::SubBody,
                            textOf(row.qualifiers[column], *m_styles)
                        };
                    }
                });
            if (row.site.has_value() && m_pageWriter)
            {
                if (hintColumn != k_noColumn && canWriteHint(row.site))
                {
                    const TagValue editedColumn = spanColumn == k_noColumn
                        ? hintColumn
                        : spanColumn;
                    connectHintCell(gridRow, row, editedColumn);
                }
                if (table.takesFootnotes)
                {
                    connectRowMenu(gridRow, row, group, notes);
                }
            }
        }
        for (const TableGroup& nested : group.groups)
        {
            addTableRows(*target, table, nested, rowsOwner, notes, hintColumn, commandColumn,
                footnotes);
        }
    }

    // Every anchor is spelled apart from the others on the page, so a url names one item. A
    // footnote's anchor is the one its mark links to, and a footnote is made after the rows of
    // its table, so no row takes it.
    void PageView::anchorItem(std::wstring name, const std::wstring_view owner, Control& item)
    {
        registerAnchor(std::move(name), owner,
            { .control = &item, .grid = nullptr, .row = nullptr, .typeTreeNode = nullptr });
    }

    void PageView::anchorRow(std::wstring name, const std::wstring_view owner,
        Grids::GridBase& grid, Grids::Row& row)
    {
        registerAnchor(std::move(name), owner,
            { .control = &row, .grid = &grid, .row = &row, .typeTreeNode = nullptr });
    }

    void PageView::registerAnchor(std::wstring name, const std::wstring_view owner,
        const AnchorTarget item)
    {
        if (name.empty())
            return;
        const std::wstring anchor = uniqueAnchorName(std::move(name), owner);
        m_browserPage.identifyHistoryControl(*item.control, anchor);
        m_anchorsByControl.insert_or_assign(item.control, anchor);
        m_targetsByAnchor.insert_or_assign(anchor, item);
    }

    std::wstring PageView::uniqueAnchorName(std::wstring name, const std::wstring_view owner) const
    {
        if (!m_targetsByAnchor.contains(name))
            return name;
        if (!owner.empty())
        {
            std::wstring owned{ owner };
            owned.append(k_ownerJoin);
            owned.append(name);
            if (!m_targetsByAnchor.contains(owned))
                return owned;
        }
        for (std::size_t ordinal = 2;; ++ordinal)
        {
            std::wstring numbered = name;
            numbered.push_back(k_ordinalMark);
            numbered.append(std::to_wstring(ordinal));
            if (!m_targetsByAnchor.contains(numbered))
                return numbered;
        }
    }

    const Control* PageView::selectedAnchorControl() const
    {
        const SingleSelectionStackView& host = m_pageScrollBox.body();
        return host.findAncestor(host.currentItem(), [this](const Control& item) {
            return m_anchorsByControl.contains(&item);
        });
    }

    void PageView::emitAnchorChange()
    {
        m_shownAnchor.clear();
        if (const Control* item = selectedAnchorControl())
            m_shownAnchor = m_anchorsByControl.find(item)->second;
        emitEvent<PageAnchorEvent>(std::wstring{ m_shownAnchor });
    }

    void PageView::reportTableRowOrder(Grids::Grid& grid)
    {
        std::vector<std::wstring> rowTargets{};
        for (ControlPtr& control : grid.controls())
        {
            const TableRow* row = control->tag<const TableRow*>();
            if (!row)
                continue;
            std::wstring target{};
            if (!row->cells.empty())
            {
                for (const Run& run : row->cells.front())
                {
                    if (run.link.empty())
                        continue;
                    target = run.link;
                    break;
                }
            }
            rowTargets.push_back(std::move(target));
        }
        emitEvent<TableRowReorderEvent>(std::move(rowTargets));
    }

    void PageView::configureCommandButton(Button& button, const Command& command)
    {
        if (const std::optional<RowIcon> icon = rowIconFor(command))
        {
            button.setButtonLayout(ButtonLayout::IconLeft);
            button.onDrawIcon([rowIcon = *icon](DrawIconEvent& event) {
                drawRowIcon(event, rowIcon);
            });
        }
        else if (command.mark.has_value())
        {
            button.setButtonLayout(ButtonLayout::IconLeft);
            button.onDrawIcon([mark = *command.mark](DrawIconEvent& event) {
                drawCommandMark(event, mark);
            });
        }
        if (command.opensWindow)
            button.setEndIcon(EndIcon::OpensWindow);
        button.onClick([this, &button, &command](ClickEvent& event) {
            if (command.link.empty())
                requestPageCommand(command.target, event.stamp);
            else if (!event.appContext().openLink(command.link, &event.form, event.stamp))
                requestLinkNavigation(command.link, button);
        });
        m_renderCallbacks.push_back([&button, &command]() {
            button.text() = Text{ command.text };
            button.tooltipText() = TooltipText{ command.tooltip };
        });
    }

    // **The setting is read whenever the button is asked**, and a change to it asks again, so a
    // command line typed on the Settings page takes the gray off a page standing behind it.
    void PageView::connectSource(Button& button, const Fact& fact)
    {
        button.text() = Text{ k_openInEditorCaption };
        button.bindEnabled([this, &fact]() {
            return !editorCommand(appContext(), fact.source->language).empty();
        });
        button.onAdjustTooltip([this, &fact](AdjustTooltipEvent& event) {
            const SourceLanguage language = fact.source->language;
            const std::wstring command = editorCommand(appContext(), language);
            if (!command.empty())
                event.text << L"Current command:" << k_endLine
                    << StyledText{ TextStyles::Code, command } << k_endLine;
            event.text << (command.empty() ? L"Set the " : L"Change the ")
                << editorLanguageName(language) << L" editor in "
                << LinkText{ editorSettingsLink(language), L"Settings" } << L".";
        });
        button.onClick([this, &fact](ClickEvent&) {
            emitEvent<PageSourceEvent>(*fact.source);
        });
        m_editorCommandConnections.push_back(onEditorCommandChange(
            appContext(), fact.source->language, [&button]() {
                button.invalidateState();
            }));
    }

    void PageView::connectFolder(Button& button, const Fact& fact)
    {
        button.text() = Text{ k_openFolder };
        button.onClick([this, &fact](ClickEvent&) {
            Platform::shellExecute(form(), fact.folder->wstring());
        });
    }

    void PageView::connectFullValue(Grids::Row& row, const Fact& fact)
    {
        row.onGetCellTooltip([this, &fact](Grids::GetCellTooltipEvent& event) {
            if (event.column().tag() == k_factValue)
            {
                if (fact.folder)
                    event.text() = appContext().fileLink(*fact.folder);
                else
                {
                    const std::wstring name = fact.file.wstring();
                    event.text() = Text{ *m_styles, appContext().fileLink(fact.file),
                        std::wstring_view{ fact.fullValue }.substr(name.size()) };
                }
            }
        });
        row.onGetCellEditorText([this, &fact](Grids::GetCellEditorTextEvent& event) {
            if (event.column().tag() == k_factValue)
                event.text = Text{ *m_styles, fact.fullValue };
        });
    }

    // **The cell shows more than the comment holds** - its types linked, a missing hint marked, an
    // event's payload named after it - so the editor opens on the comment's own words, a
    // paragraph to a line.
    void PageView::connectHintCell(Grids::Row& gridRow, const TableRow& row,
        const TagValue hintColumn)
    {
        gridRow.onGetCellEditorText([this, &row, hintColumn](Grids::GetCellEditorTextEvent& event) {
            if (event.column().tag().value == hintColumn && row.site.has_value())
                event.text = Text{ *m_styles, hintSource(*row.site->comment) };
        });
        gridRow.onAcceptCellText([this, &row, hintColumn](Grids::AcceptCellTextEvent& event) {
            if (event.column().tag().value != hintColumn)
                return;
            // A copy: the write refreshes the page, which moves new words into the row.
            const CommentSite site = *row.site;
            const std::wstring refusal = m_pageWriter->writeHint(site, event.text().plainText());
            if (!refusal.empty())
                event.refuse(refusal);
        });
    }

    // The row is the subject of its menu, so the commands are claimed and answered here; each
    // edit waits for the menu to close over the row.
    void PageView::connectRowMenu(Grids::Row& gridRow, const TableRow& row,
        const TableGroup& group, StackPanel& notes)
    {
        gridRow.onGetActionState([this, &row](GetActionStateEvent& event) {
            const bool written = footnoteOf(row) != nullptr;
            if (&event.action == &Actions::editFootnote && written)
                event.claim({});
            else if (&event.action == &Actions::addFootnote && !written)
            {
                event.claim({ .enabled = canAddFootnote(row) });
            }
        });
        gridRow.onActionClick([this, &row, &group, &notes](ActionClickEvent& event) {
            if (&event.action == &Actions::editFootnote)
            {
                const PageFootnote* footnote = footnoteOf(row);
                if (!footnote)
                    return;
                const std::size_t index = static_cast<std::size_t>(footnote - m_footnotes.data());
                deferAction([this, index]() {
                    editFootnote(m_footnotes[index]);
                });
            }
            else if (&event.action == &Actions::addFootnote)
            {
                deferAction([this, &row, &group, &notes]() {
                    addFootnote(row, group, notes);
                });
            }
        });
        gridRow.onContextPopup([this, &row, &gridRow](ContextPopupEvent& event) {
            Menu menu{ gridRow };
            menu.add(footnoteOf(row) ? Actions::editFootnote : Actions::addFootnote);
            event.stopPropagation();
            menu.execute();
        });
    }

    void PageView::connectHintBox(HintBox& box, const std::optional<CommentSite>& site)
    {
        if (canWriteHint(site))
            box.bindHintSource(*m_pageWriter, *site);
    }

    // Every slot claims Edit footnote for the words it shows, and offers it on the box's menu
    // beside the box's own commands.
    FootnoteSlot& PageView::addFootnoteSlot(StackPanel& holder, PageFootnote footnote,
        const Padding padding)
    {
        FootnoteSlot& slot = holder.add<FootnoteSlot>(padding);
        footnote.slot = &slot;
        const std::size_t index = m_footnotes.size();
        const std::wstring anchor = footnote.anchor;
        m_footnotes.push_back(std::move(footnote));
        TextBox& renderedTextBox = slot.renderedTextBox();
        connectLinks(renderedTextBox);
        if (!anchor.empty())
            anchorItem(anchor, {}, renderedTextBox);
        renderedTextBox.onGetActionState([this](GetActionStateEvent& event) {
            if (&event.action == &Actions::editFootnote)
                event.claim({ .enabled = m_pageWriter != nullptr });
        });
        renderedTextBox.onActionClick([this, index](ActionClickEvent& event) {
            if (&event.action != &Actions::editFootnote)
                return;
            deferAction([this, index]() {
                editFootnote(m_footnotes[index]);
            });
        });
        renderedTextBox.onAdjustContextPopup([](AdjustContextPopupEvent& event) {
            event.actions.push_back(nullptr);
            event.actions.push_back(&Actions::editFootnote);
        });
        m_renderCallbacks.push_back([this, index]() {
            const PageFootnote& entry = m_footnotes[index];
            const Excerpt& excerpt = *entry.excerpt;
            Text text{ *m_styles };
            if (excerpt.shownAt.has_value())
            {
                const Runs name = entry.row ? entry.row->cells.front() : Runs{};
                const std::wstring holder = shownAnchorOf(excerpt.from);
                const std::wstring link = holder.empty()
                    ? std::wstring{}
                    : Url{ {}, holder }.str();
                writeShownAt(text, entry.anchor, k_mark, name, *excerpt.shownAt, link);
            }
            else if (entry.row)
            {
                writeFootnote(text, entry.anchor, k_mark, entry.row->cells.front(), excerpt);
            }
            else
            {
                writeBlocks(text, excerpt.blocks);
            }
            entry.slot->renderedTextBox().text() = text;
        });
        return slot;
    }

    void PageView::editFootnote(const PageFootnote& footnote) const
    {
        if (!m_pageWriter || footnote.slot->editing())
            return;
        footnote.slot->beginEditing(*m_pageWriter,
            m_pageWriter->loadFootnoteDraft(footnote.excerpt->from));
    }

    // **A footnote not written yet stands under the table** only while its editor does: written,
    // the page is built again with it; left, its slot goes.
    void PageView::addFootnote(const TableRow& row, const TableGroup& group, StackPanel& notes)
    {
        if (!canAddFootnote(row))
        {
            return;
        }
        FootnoteSlot* slot;
        if (const auto found = m_draftSlotsByRow.find(&row); found != m_draftSlotsByRow.end())
        {
            slot = found->second;
        }
        else
        {
            slot = &notes.add<FootnoteSlot>(Padding{ k_prosePadding, k_footnotePadding });
            connectLinks(slot->renderedTextBox());
            m_draftSlotsByRow.emplace(&row, slot);
        }
        if (slot->editing())
            return;
        slot->setVisible(true);
        const FootnoteHome& home = group.footnoteHome ? *group.footnoteHome : *m_page.footnoteHome;
        slot->beginEditing(*m_pageWriter, m_pageWriter->createFootnoteDraft(*row.site, home));
    }

    auto PageView::footnoteOf(const TableRow& row) const -> const PageFootnote*
    {
        for (const PageFootnote& footnote : m_footnotes)
        {
            if (footnote.row == &row)
                return &footnote;
        }
        return nullptr;
    }

    std::wstring PageView::shownAnchorOf(const Reference& reference) const
    {
        for (const PageFootnote& footnote : m_footnotes)
        {
            const Reference& from = footnote.excerpt->from;
            const bool reaches = from.note == reference.note && from.anchor == reference.anchor;
            if (reaches && !footnote.excerpt->shownAt.has_value() && !footnote.anchor.empty())
                return footnote.anchor;
        }
        return {};
    }

    // A comment whose See reaches no section is a reference to mend by hand, not one to add to.
    bool PageView::canAddFootnote(const TableRow& row) const
    {
        return m_pageWriter && row.site.has_value() && !row.site->comment->reference
            && m_page.footnoteHome.has_value();
    }

    void PageView::deferAction(std::function<void()> action)
    {
        m_pendingAction = std::move(action);
        m_actionTimer.post();
    }

    void PageView::render()
    {
        for (const RenderCallback& each : m_renderCallbacks)
            each();
    }

    // **A link is answered by whoever shows the page**, a footnote's as much as a page's: a
    // footnote is an anchor of the page, and where a tab stands is the browser's to record.
    // See Browser
    void PageView::connectLinks(Grids::Grid& grid)
    {
        grid.onLinkClick([this](LinkClickEvent& event) {
            requestLinkNavigation(event.target, event.sender());
        });
        grid.onLinkContextPopup([this](LinkContextPopupEvent& event) {
            showLinkMenu(*event.popup.control, event.target, event.popup);
        });
        grid.onGetLinkTooltip([this](GetLinkTooltipEvent& event) {
            if (event.tooltip.text.empty())
            {
                writePreview(event.tooltip.text, event.target);
            }
        });
    }

    void PageView::connectLinks(TextBox& box)
    {
        box.onLinkClick([this](LinkClickEvent& event) {
            requestLinkNavigation(event.target, event.sender());
        });
        box.onLinkContextPopup([this](LinkContextPopupEvent& event) {
            showLinkMenu(event.sender(), event.target, event.popup);
        });
        // The box previews an anchor's paragraph itself, into the text the handler leaves.
        box.onGetLinkTooltip([this](GetLinkTooltipEvent& event) {
            event.tooltip.text = Text{ *m_styles };
            writePreview(event.tooltip.text, event.target);
        });
    }

    void PageView::connectLinks(ExpanderHeader& header)
    {
        header.onLinkClick([this](LinkClickEvent& event) {
            requestLinkNavigation(event.target, event.sender());
        });
        header.onLinkContextPopup([this](LinkContextPopupEvent& event) {
            showLinkMenu(event.sender(), event.target, event.popup);
        });
    }

    // **Whoever shows the page says which type a link names**: a name alone may name namesakes,
    // and only the browser reads a link against the page it stands on.
    bool PageView::writePreview(Text& text, const std::wstring_view link) const
    {
        if (!m_page.surface)
            return false;
        PageLinkTypeEvent event{ std::wstring{ link } };
        emitEvent(event);
        if (!event.type)
            return false;
        const std::optional<Preview> preview = previewOf(*m_page.surface, *event.type);
        if (!preview.has_value())
            return false;
        text = Text{ *m_styles };
        writeSignature(text, preview->code, false, preview->language);
        return true;
    }

    void PageView::connectHead()
    {
        connectLinks(m_pageHead.titleBox());
    }

    void PageView::requestLinkNavigation(std::wstring target, Control& source) const
    {
        emitEvent<PageLinkEvent>(std::move(target), source);
    }

    // **A command is answered by whoever shows the page**, as a link is: what it is about was
    // spelled by whoever built the page, and the page may be one of the things its answer takes
    // down.
    void PageView::requestPageCommand(std::wstring target, const InputStamp stamp) const
    {
        emitEvent<PageCommandEvent>(std::move(target), stamp);
    }

    // **The menu names two commands and settles neither**: Open and Open in new tab are the
    // browser's, answered against the path this page names - the link the menu is up for, held for
    // exactly that long, so a target the surface does not carry arrives grayed. An anchor of the
    // page is a move on the page standing, and no menu is made for one. Stopped before the menu
    // runs, so nothing above raises a second menu behind it. See Browser
    void PageView::showLinkMenu(Control& owner, std::wstring_view target, ContextPopupEvent& event)
    {
        if (target.starts_with(k_anchorPrefix))
            return;
        m_linkMenuTarget = target;
        m_linkMenuOwner = &owner;
        Menu::executeContext(owner, event, { &Browser::Actions::Open, &Browser::Actions::OpenInNewTab },
            { .propagation = ContextPropagation::StopAlways });
        m_linkMenuTarget.clear();
        m_linkMenuOwner = nullptr;
    }

    bool PageView::hasFootnotes(const Table& table)
    {
        return std::ranges::any_of(table.groups, [](const TableGroup& group) {
            return hasFootnotes(group);
        });
    }

    bool PageView::hasFootnotes(const TableGroup& group)
    {
        const bool inRows = std::ranges::any_of(group.rows, [](const TableRow& row) {
            return row.excerpt.has_value();
        });
        return inRows || std::ranges::any_of(group.groups, [](const TableGroup& nested) {
            return hasFootnotes(nested);
        });
    }

    bool PageView::hasCommands(const Table& table)
    {
        return std::ranges::any_of(table.groups, [](const TableGroup& group) {
            return hasCommands(group);
        });
    }

    bool PageView::hasCommands(const TableGroup& group)
    {
        const bool inRows = std::ranges::any_of(group.rows, [](const TableRow& row) {
            return row.command.has_value();
        });
        return inRows || std::ranges::any_of(group.groups, [](const TableGroup& nested) {
            return hasCommands(nested);
        });
    }

    bool PageView::writesHints(const TableGroup& group) const
    {
        const bool inRows = std::ranges::any_of(group.rows, [this](const TableRow& row) {
            return canWriteHint(row.site);
        });
        return inRows || std::ranges::any_of(group.groups, [this](const TableGroup& nested) {
            return writesHints(nested);
        });
    }

    bool PageView::canWriteHint(const std::optional<CommentSite>& site) const
    {
        return m_pageWriter && site.has_value() && m_pageWriter->canWriteHint(*site);
    }

    std::wstring PageView::footnoteAnchor(const std::size_t index)
    {
        return L"n" + std::to_wstring(index);
    }

    void PageView::writeLabel(Text& text, const TableGroup& group)
    {
        if (group.pageKind.has_value())
        {
            const std::optional<RowIcon> icon = rowIconFor(*group.pageKind, nullptr);
            if (icon.has_value())
                text << rowIcon(*icon) << k_cellIconGap;
        }
        writeRuns(text, group.label);
    }

    // The empty cells a hint takes are the ones right before it, and never the first column,
    // which names the row.
    TagValue PageView::hintSpanColumn(const TableRow& row, const bool takesEmptyCells)
    {
        if (!takesEmptyCells || row.cells.size() < 3)
            return k_noColumn;
        const std::size_t lastCell = row.cells.size() - 1;
        std::size_t from = lastCell;
        while (from > 1 && row.cells[from - 1].empty())
            --from;
        if (from == lastCell)
            return k_noColumn;
        return acrossColumn(from);
    }

    TagValue PageView::acrossColumn(const std::size_t from)
    {
        return k_acrossColumn + from;
    }

    bool PageView::isAcrossColumn(const TagValue column)
    {
        return column > k_acrossColumn && column < k_commandColumn;
    }
}
