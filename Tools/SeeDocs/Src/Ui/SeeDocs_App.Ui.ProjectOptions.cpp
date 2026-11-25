module SeeDocs_App.Ui.ProjectOptions;

import SeeDocs_App.Ui.Browser;
import SeeDocs_App.Ui.Editing;
import SeeDocs_App.Ui.FolderBox;
import SeeDocs_App.Ui.Workspace;
import SeeDocs_App.Project;
import SeeDocs_App.Surface;

import ClaFi.App.Settings;

import ClaFi.Controls.Button;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.Grids;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.Spacer;
import ClaFi.Controls.Stack;

import ClaFi.Icons.MessageIcons;
import ClaFi.Icons.XMark;

import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.Core.Context.AppContext;
import ClaFi.StdLib;

namespace SeeDocs_App::Ui
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    namespace
    {
        // **The widest a path may make the page.** The column is as wide as what it holds, so a
        // long path left to itself would stretch every row under it; past this it is trimmed, and
        // the tooltip over it shows the rest.
        constexpr float k_pathWidth = 440.0f;
        constexpr float k_rowSpacing = 10.0f;    // between the parts of a row
        constexpr float k_fieldWidth = 440.0f;   // the narrowest a field stands
        constexpr float k_choiceIndent = 20.0f;  // a set of choices in from its caption
        constexpr float k_removeSize = 20.0f;
        constexpr float k_removeMark = 8.0f;
        // The project's own rows stand at the top as a group's body does: set in by as much, and
        // spaced as its rows are.
        constexpr Padding k_headPadding{ 12.0f, 0.0f };
        constexpr float k_headSpacing = 6.0f;
        constexpr std::wstring_view k_stubText = L"e.g. C:\\My Code";   // what the stub's cell reads
        constexpr std::wstring_view k_browseText = L"\u2026"; // Tree dots
        constexpr std::wstring_view k_browseTooltip = L"Browse";
        constexpr std::wstring_view k_pickTitle = L"Pick a folder of sources";

        // What a choice's state is read from, and what a click on it does.
        using GetStateFunc = std::function<bool()>;
        using ChooseFunc = std::function<void()>;

        class SourceChangeEvent : public ::ClaFi::Event
        {
            //using Event::Event;
        };

        // The project's name, typed into where it stands and kept in the project's folder.
        class NameBox : public WordsBox
        {
        public:
            NameBox(const CreateParams&, Workspace&, OpenProject&, PlaceHolderText folderName);
        protected:
            [[nodiscard]] std::wstring writeWords(std::wstring_view words) override;
        private:
            Workspace& m_workspace;
            OpenProject& m_project;
        };

        class SourceRow;

        // The folders of sources in a grid, a row each, over the stub a folder is added through.
        class SourceList : public Grids::Grid
        {
        public:
            SourceList(const CreateParams&, Workspace&, OpenProject&);
        public:
            // The grid's columns, as their tags name them.
            enum class SourceColumn : TagValue
            {
                Path,
                Browse,
                Subfolders,
                Remove
            };
        public:
            [[nodiscard]] Workspace& workspace() { return m_workspace; }
            [[nodiscard]] OpenProject& project() { return m_project; }
            [[nodiscard]] Grids::Column& column(SourceColumn tag)
                { return columnByTag(Tag{ tag }); }
            [[nodiscard]] bool readsSubfolders(std::wstring_view source) const;
            void changed() const
            {
                auto event = SourceChangeEvent{};
                emitEvent(event);
            }
            void addStub();
            // Stops reading the row's folder and takes the row out on the next tick, outside the
            // edit or the click that asked; the selection lands on the row under it.
            void removeLater(SourceRow&);
        protected:
            bool defaultCanMoveItem(Control&) override;   // the stub stays under the folders
            void itemsMoved(ItemsMoveEvent&) override;    // the folders are read in the rows' order
        private:
            using Rows = std::vector<SourceRow*>;
        private:
            void removePending();
        private:
            Workspace& m_workspace;
            OpenProject& m_project;
            Rows m_rows{};      // the rows standing, the stub last
            Rows m_pending{};   // the rows asked to go
            UiTimer m_removeTimer{};
        };

        // One folder of sources, or the stub under them: a row with no folder yet. See README
        class SourceRow : public Grids::RowContainer
        {
        public:
            SourceRow(const CreateParams&, Grids::GridDescriptor&,  SourceList&, std::wstring source);
        public:
            [[nodiscard]] const std::wstring& source() const { return m_source; }
            [[nodiscard]] bool isStub() const { return m_source.empty(); }
            // Writes the source in the row's place, or as one more; the reason where refused.
            [[nodiscard]] std::wstring take(std::wstring_view written);
        protected:
            void getCellText(const Grids::Column&, Text&) override;   // the folder read, in full
            void getCellEditorText(Grids::GetCellEditorTextEvent&) override;   // the words written
        private:
            void addAnswers();   // the check and the cross, which the stub has not got
            void accept(Grids::AcceptCellTextEvent&);
            void browse();
            [[nodiscard]] bool isPath(const Grids::Column&) const;
        private:
            SourceList& m_list;
            std::wstring m_source;   // as written, empty on the stub
            FolderSuggester m_folders{};   // what the path's editor completes from
        };

        // **The age is worked out when the page is built**, and after a rescan. It does not tick
        // while the page stands.
        [[nodiscard]] Text scanText(const OpenProject& project)
        {
            const ScanStamp scanned = Workspace::scanned(project);
            if (!scanned)
                return Text{ L"Last scan: not recorded" };
            const std::chrono::sys_seconds now =
                std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
            return Text{ L"Last scan: " + ageSpelling(*scanned, now) };
        }

        // The syntax's examples in the spot ink, the words round them plain.
        [[nodiscard]] TooltipText seeLinksTooltip()
        {
            TooltipText text;
            text << L"A comment ending in " << ColoredText{ InkColor::Spot, L"See <note>" }
                << L" or " << ColoredText{ InkColor::Spot, L"See <note>#<anchor>" }
                << L" links that footnote, and the See is left out of the hint";
            text << k_endLine << LinkText{ L"https://seedocs.app/#hints", L"Hints and footnotes" };
            return text;
        }

        // The column a set of choices stands in, whose answers redraw each other.
        [[nodiscard]] StackPanel& addChoiceSet(StackPanel& group)
        {
            return group.add<StackPanel>(Orientation::Vertical, Padding{ 0.0f });
        }

        // A caption in the group's own column, and under it the set of choices it names, set in
        // from it.
        [[nodiscard]] StackPanel& addChoiceSet(StackPanel& group, const std::wstring_view caption)
        {
            group.add<Label>(Text{ caption });
            return group.add<StackPanel>(Orientation::Vertical, Padding{ k_choiceIndent, 0.0f });
        }

        // One answer of a set, chosen while chosen() says so and grayed while enabled() says
        // not; a click runs choose() and redraws every answer of the set. The mark stands where
        // a label's text stands, as on the Settings page.
        void addChoice(StackPanel& set, const std::wstring_view caption, const std::wstring_view tooltip,
            GetStateFunc isSelectedFunc, ChooseFunc selectFunc, GetStateFunc isEnabledFunc = {})
        {
            set.add<RadioButton>(
                caption,
                TooltipText{ tooltip },
                Padding{ 0.0f, set.styleMetrics(UiElement::ListItem).padding.y },
                HorizontalAlign::Left,
                RadioButton::OnGetState{ [isSelectedFunc, isEnabledFunc](GetStateEvent& event) {
                    event.state.selected = isSelectedFunc();
                    if (isEnabledFunc)
                        event.state.enabled = isEnabledFunc();
                } },
                RadioButton::OnClick{ [isSelectedFunc, selectFunc](ClickEvent& event) {
                    if (!isSelectedFunc())
                        selectFunc();
                    event.control->invalidateSiblingStates();
                } }
            );
        }
    }

    // **The page stands through a scan of its project.** A scan shows the surface again, and the
    // browser keeps the selected tab's options page while it does - see SurfaceBrowser - so a
    // button writes what came of it onto the page once the work is done. The project's own rows
    // stand under the page's title with no group of their own; the groups follow.
    void buildProjectOptions(AppMenuPage& page, Workspace& workspace, OpenProject& project)
    {
        StackPanel& group = page.addGroup(L"Project name");
        //StackPanel& group = page.add<StackPanel>(
        //    Orientation::Vertical,
        //    k_headPadding,
        //    Spacing{ k_headSpacing }
        //);
        NameBox& name = group.add<NameBox>(
            workspace,
            project,
            PlaceHolderText{ project.project.folderName() }
        );
        name.setBorder(group.styleMetrics(UiElement::Button).border);
        name.showWords(Text{ project.project.name });
        group.add<LabelWithTextLayout>(
            page.appContext().fileLink(project.project.folder),
            TextFormat{ InkGrade::Muted },
            WordWrap::No,
            MaxSize{ k_pathWidth, k_maxFloat },
            TooltipText{ L"The project's own folder: its properties and data" }
        );

        StackPanel& sourcesSection = page.addGroup(L"Sources");
        auto& sources = sourcesSection.add<SourceList>(workspace, project);

        // Scan row
        StackPanel& scanRow = sourcesSection.add<StackPanel>(
            Orientation::Horizontal,
            Spacing{ k_rowSpacing }
        );
        Label& scanLine = scanRow.add<Label>(
            scanText(project),
            WordWrap::No,
            VerticalAlign::Center
        );
        // What every change that reads the sources again ends with.
        const ChooseFunc rescanned = [&project, &scanLine]() {
            scanLine.text() = scanText(project);
            scanLine.invalidateFormAlign();
            };

        scanRow.add<FlexSpacer>();
        scanRow.add<Button>(
            L"Rescan",
            VerticalAlign::Center,
            TooltipText{ L"Scan the source folders for changes" },
            Button::OnClick{ [&workspace, &project, rescanned](ClickEvent&) {
                workspace.rescan(project);
                rescanned();
            } }
        );

        sources.connectEvent([rescanned](SourceChangeEvent&) {
            rescanned();
        });


        StackPanel& scan = page.addGroup(L"Scan options");
        StackPanel& readAs = addChoiceSet(scan, L"Read sources as");
        addChoice(readAs, L"Any C++ and Delphi",
            L"Anyone's C++ and Delphi files",
            [&project]() {
                return project.project.mode == ScanMode::AnyCppAndDelphi;
            },
            [&workspace, &project, rescanned]() {
                workspace.setMode(project, ScanMode::AnyCppAndDelphi);
                rescanned();
            });
        addChoice(readAs, L"ClaFi modules",
            L"Module interfaces and implementation units that adhere ClaFi declaration routines",
            [&project]() {
                return project.project.mode == ScanMode::ClaFiModules;
            },
            [&workspace, &project, rescanned]() {
                workspace.setMode(project, ScanMode::ClaFiModules);
                rescanned();
            });
        StackPanel& hints = addChoiceSet(scan, L"Hints format");
        addChoice(hints, L"Every recognizable comment",
            L"Takes the whole comment above a declaration, however it is written, as its hint",
            [&project]() {
                return project.project.hints.format == HintFormat::AnyComment;
            },
            [&workspace, &project, rescanned]() {
                HintRules rules = project.project.hints;
                rules.format = HintFormat::AnyComment;
                workspace.setHints(project, rules);
                rescanned();
            });
        addChoice(hints, L"Only comments starting with ///",
            L"Takes a comment as a hint only where it opens with three slashes",
            [&project]() {
                return project.project.hints.format == HintFormat::TripleSlash;
            },
            [&workspace, &project, rescanned]() {
                HintRules rules = project.project.hints;
                rules.format = HintFormat::TripleSlash;
                workspace.setHints(project, rules);
                rescanned();
            });
        hints.add<CheckBox>(
            L"Use SeeLinks syntax",
            seeLinksTooltip(),
            Padding{ 0.0f, hints.styleMetrics(UiElement::ListItem).padding.y },
            HorizontalAlign::Left,
            CheckBox::OnGetState{ [&project](GetStateEvent& event) {
                event.state.selected = project.project.hints.seeLinks;
            } },
            CheckBox::OnClick{ [&workspace, &project, rescanned](ClickEvent& event) {
                HintRules rules = project.project.hints;
                rules.seeLinks = !rules.seeLinks;
                workspace.setHints(project, rules);
                rescanned();
                event.control->invalidateState();
            } }
        );

        StackPanel& edits = page.addGroup(L"Edit hints");
        StackPanel& editChoices = addChoiceSet(edits);
        addChoice(editChoices, L"Not allowed",
            L"Hints are read, and never written back",
            [&project]() {
                return project.project.edits == HintEdits::None;
            },
            [&workspace, &project]() {
                workspace.setEdits(project, HintEdits::None);
            });
        addChoice(editChoices, L"Directly to the source tree (no undo)",
            L"A hint edited on a page is written into its source file at once",
            [&project]() {
                return project.project.edits == HintEdits::Direct;
            },
            [&workspace, &project]() {
                workspace.setEdits(project, HintEdits::Direct);
            });
    }

    // NameBox

    namespace
    {
        // Set as the new project dialog's boxes are, in heading type. Emptied, it shows the
        // folder's name in its place - the name an empty one gives.
        NameBox::NameBox(const CreateParams& params, Workspace& workspace, OpenProject& project,
            PlaceHolderText folderName)
            :
            WordsBox{
                params,

                UiElement::Section,
                Radius{ params.styleMetrics(UiElement::Button).radius },
                params.styleMetrics(UiElement::Button).padding,
                MinSize{ k_fieldWidth, 0.0f },

                TextFormat{ TextStyles::Heading },
                WordWrap::No,
                VerticalTextAnchor::Center,
                std::move(folderName),
                TooltipText{ L"Name the project. An empty name uses the folder name" }
            },
            m_workspace{ workspace },
            m_project{ project }
        {
        }

        // The box shows the name the project goes by afterwards, the folder's for an empty one.
        std::wstring NameBox::writeWords(const std::wstring_view words)
        {
            if (!edited())
                return {};
            showWords(Text{ m_workspace.rename(m_project, words) });
            return {};
        }
    }

    // SourceList

    namespace
    {
        SourceList::SourceList(const CreateParams& params, Workspace& workspace,
            OpenProject& project)
            :
            Grids::Grid{
                params,
                UiElement::Grid,
                FocusScope::No,
                NavigationReach::No,
                MouseFocus::Parent,
                Grids::GridLines::Horizontal,
                ItemsOrder::Rearrangeable
            },
            m_workspace{ workspace },
            m_project{ project }
        {
            columns().add(Tag{ SourceColumn::Path }, Grids::ColumnWidthMode::Fill,
                EditorMode::Editable);
            columns().add(Tag{ SourceColumn::Browse }, Grids::CellHighlightMode::Control);
            columns().add(Tag{ SourceColumn::Subfolders });
            columns().add(Tag{ SourceColumn::Remove });
            m_removeTimer.onTick([this](TimerEvent&) {
                removePending();
            });
            for (const ProjectSource& source : m_project.project.sources)
                m_rows.push_back(&add<SourceRow>(*this, source.written));
            m_rows.push_back(&add<SourceRow>(*this, std::wstring{}));
        }

        bool SourceList::readsSubfolders(const std::wstring_view source) const
        {
            for (const ProjectSource& entry : m_project.project.sources)
            {
                if (entry.written == source)
                    return entry.subfolders;
            }
            return true;
        }

        void SourceList::addStub()
        {
            m_rows.push_back(&add<SourceRow>(*this, std::wstring{}));
            invalidateFormAlign();
        }

        void SourceList::removeLater(SourceRow& row)
        {
            if (std::ranges::find(m_pending, &row) != m_pending.end())
                return;
            m_pending.push_back(&row);
            m_removeTimer.start(MilliSeconds{ 0u });
        }

        // The stub is never removed, so a row always has one under it to land on.
        void SourceList::removePending()
        {
            Rows going{};
            std::swap(going, m_pending);
            for (SourceRow* row : going)
            {
                m_workspace.removeSource(m_project, row->source());
                const Rows::iterator next = m_rows.erase(std::ranges::find(m_rows, row));
                const bool held = row->containsNested(Input::focusHolder())
                    || descriptor().selectedRow() == row;
                row->deleteSelf();
                if (held)
                    selectCell(**next, &column(SourceColumn::Path));
            }
            invalidateFormAlign();
            changed();
        }

        bool SourceList::defaultCanMoveItem(Control& item)
        {
            if (!Grids::Grid::defaultCanMoveItem(item))
                return false;
            return !static_cast<const SourceRow&>(item).isStub();
        }

        void SourceList::itemsMoved(ItemsMoveEvent&)
        {
            Rows rows{};
            std::vector<std::wstring_view> order{};
            for (ControlPtr& control : controls())
            {
                const Rows::iterator found = std::ranges::find_if(m_rows,
                    [&control](const SourceRow* row) {
                        return row == &*control;
                    });
                if (found == m_rows.end())
                    continue;
                rows.push_back(*found);
                if (!(*found)->isStub())
                    order.push_back((*found)->source());
            }
            m_rows = std::move(rows);
            m_workspace.orderSources(m_project, order);
            changed();
        }
    }

    // SourceRow

    namespace
    {
        SourceRow::SourceRow(const CreateParams& params, Grids::GridDescriptor& descriptor,
            SourceList& list, std::wstring source)
            :
            Grids::RowContainer{ params, descriptor },
            m_list{ list },
            m_source{ std::move(source) }
        {
            m_folders.setBase(m_list.project().project.folder);
            addControl<Button>(
                m_list.column(SourceList::SourceColumn::Browse),
                k_browseText,
                VerticalAlign::Center,
                HorizontalTextAnchor::Center,
                VerticalTextAnchor::Center,
                TooltipText{ k_browseTooltip },
                Button::OnClick{ [this](ClickEvent&) {
                    browse();
                } }
            );
            onAcceptCellText([this](Grids::AcceptCellTextEvent& event) {
                accept(event);
            });
            if (!isStub())
                addAnswers();
        }

        void SourceRow::addAnswers()
        {
            addControl<CheckBox>(
                m_list.column(SourceList::SourceColumn::Subfolders),
                L"Include subfolders",
                VerticalAlign::Center,
                TooltipText{ L"Scan this folder recursively" },
                styleMetrics(UiElement::ListItem).padding,
                CheckBox::OnGetState{ [this](GetStateEvent& event) {
                    event.state.selected = m_list.readsSubfolders(m_source);
                } },
                CheckBox::OnClick{ [this](ClickEvent& event) {
                    m_list.workspace().setSubfolders(m_list.project(), m_source,
                        !m_list.readsSubfolders(m_source));
                    event.control->invalidateState();
                    m_list.changed();
                } }
            );
            addControl<ToolButton>(
                m_list.column(SourceList::SourceColumn::Remove),
                L"Remove",
                FixedSize{ k_removeSize },
                ButtonViewMode::IconOnly,
                IconSize{ k_removeMark },
                VerticalAlign::Center,
                ButtonBase::OnDrawIcon{ Icons::XMark::draw },
                TooltipText{ L"Remove source" },
                Button::OnClick{ [this](ClickEvent&) {
                    m_list.removeLater(*this);
                } }
            );
            invalidateFormAlign();
        }

        bool SourceRow::isPath(const Grids::Column& column) const
        {
            return column.tag().value == static_cast<TagValue>(SourceList::SourceColumn::Path);
        }

        void SourceRow::getCellText(const Grids::Column& column, Text& text)
        {
            if (!isPath(column))
            {
                Grids::RowContainer::getCellText(column, text);
                return;
            }
            if (isStub())
                text << ColoredText{ InkGrade::Muted, k_stubText };
            else
                text << appContext().fileLink(m_list.project().project.readSource(m_source));
        }

        void SourceRow::getCellEditorText(Grids::GetCellEditorTextEvent& event)
        {
            if (!isPath(event.column()))
            {
                Grids::RowContainer::getCellEditorText(event);
                return;
            }
            event.text = Text{ m_source };
            event.suggester = &m_folders;
            event.stopPropagation();
        }

        // An edit emptied stops reading the folder; the stub emptied stays the stub.
        void SourceRow::accept(Grids::AcceptCellTextEvent& event)
        {
            if (!isPath(event.column()))
                return;
            event.stopPropagation();
            const std::wstring typed{ trimmed(event.text().plainText()) };
            if (typed.empty())
            {
                if (!isStub())
                    m_list.removeLater(*this);
                return;
            }
            const std::wstring refusal = take(typed);
            if (!refusal.empty())
                event.refuse(refusal);
        }

        std::wstring SourceRow::take(const std::wstring_view written)
        {
            Workspace& workspace = m_list.workspace();
            OpenProject& project = m_list.project();
            const bool stub = isStub();
            std::wstring refusal = stub
                ? workspace.addSource(project, written)
                : workspace.replaceSource(project, m_source, written);
            if (!refusal.empty())
                return refusal;
            m_source = written;
            invalidate();
            if (stub)
            {
                addAnswers();
                m_list.addStub();
            }
            m_list.changed();
            return {};
        }

        // A folder refused - one read already - is said at the row, the way a box would say it.
        void SourceRow::browse()
        {
            const Project& project = m_list.project().project;
            std::filesystem::path start = project.folder;
            if (!isStub())
                start = project.readSource(m_source);
            else if (!project.sources.empty())
                start = project.readSource(project.sources.back().written);
            std::error_code error;
            while (!std::filesystem::is_directory(start, error))
            {
                const std::filesystem::path parent = start.parent_path();
                if (parent == start)
                    break;
                start = parent;
            }
            const std::optional<std::filesystem::path> picked =
                Platform::pickFolder(&form(), k_pickTitle, start);
            if (!picked)
                return;
            const std::wstring refusal = take(project.writtenSource(*picked));
            if (!refusal.empty())
                ContextMessage::show(*this, Icons::messageText(MessageIcon::Error, refusal));
        }
    }
}
