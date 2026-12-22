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
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.Spacer;
import ClaFi.Controls.Stack;

import ClaFi.Icons.MessageIcons;
import ClaFi.Icons.XMark;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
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
        constexpr std::wstring_view k_stubText = L"Choose a source folder";
        constexpr std::wstring_view k_browseText = L"\u2026"; // Tree dots
        constexpr std::wstring_view k_browseTooltip = L"Browse";
        constexpr std::wstring_view k_pickTitle = L"Pick a folder of sources";

        // What a choice's state is read from, and what a click on it does.
        using ChoicePredicate = std::function<bool()>;
        using ChoiceCallback = std::function<void()>;

        class SourceChangeEvent : public ::ClaFi::Event
        {
            //using Event::Event;
        };

        class ProjectNameBox : public ProjectTextBox<SingleLinePrompt>
        {
        public:
            ProjectNameBox(const CreateParams&, Workspace&, OpenProject&);
        protected:
            [[nodiscard]] bool saveText() override;
        private:
            Workspace& m_workspace;
            OpenProject& m_project;
        };

        class SourceRow;

        // The last row stays empty so the user can add another source folder.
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
            void emitSourceChange() const
            {
                emitEvent<SourceChangeEvent>();
            }
            void addEmptySourceRow();
            // Stops reading the row's folder and takes the row out on the next tick, outside the
            // edit or the click that asked; the selection lands on the row under it.
            void scheduleRowRemoval(SourceRow&);
        protected:
            bool defaultCanDragItem(Control& item) override;   // the empty row stays last
            void itemsReordered(ItemReorderEvent&) override;
        private:
            using SourceRows = std::vector<SourceRow*>;
        private:
            void removeQueuedRows();
        private:
            Workspace& m_workspace;
            OpenProject& m_project;
            SourceRows m_sourceRows{};
            SourceRows m_rowsPendingRemoval{};
            UiTimer m_rowRemovalTimer{};
        };

        // A source folder or the empty row below the folders. See README
        class SourceRow : public Grids::RowContainer
        {
        public:
            SourceRow(const CreateParams&, Grids::GridDescriptor&,  SourceList&, std::wstring source);
        public:
            [[nodiscard]] const std::wstring& writtenPath() const { return m_writtenPath; }
            [[nodiscard]] bool isEmptySourceRow() const { return m_writtenPath.empty(); }
            // Add or replace a folder. Return an empty string on success or the reason for refusal.
            [[nodiscard]] std::wstring trySetSourcePath(std::wstring_view written);
        protected:
            void getCellText(const Grids::Column&, Text&) override;   // the folder read, in full
            void getCellEditorText(Grids::GetCellEditorTextEvent&) override;   // the words written
        private:
            void addSubfolderAndRemoveControls();
            void acceptPathEdit(Grids::AcceptCellTextEvent&);
            void browseForSourceFolder();
            [[nodiscard]] bool isPathColumn(const Grids::Column&) const;
        private:
            SourceList& m_sourceList;
            std::wstring m_writtenPath;   // as entered, before resolving a relative path
            FolderSuggestionProvider m_folderSuggestions{};   // what the path's editor completes from
        };

        // **The age is worked out when the page is built**, and after a rescan. It does not tick
        // while the page stands.
        [[nodiscard]] Text lastScanText(const OpenProject& project)
        {
            const ScanStamp scanned = Workspace::lastScanTime(project);
            if (!scanned)
                return Text{ L"Last scan: not recorded" };
            const std::chrono::sys_seconds now =
                std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
            return Text{ L"Last scan: " + formatTimeAgo(*scanned, now) };
        }

        ProjectNameBox::ProjectNameBox(const CreateParams& params, Workspace& workspace,
            OpenProject& project)
            :
            ProjectTextBox{
                params,
                MinSize{ k_fieldWidth, 0.0f },
                TextFormat{ TextStyles::Heading },
                VerticalTextAnchor::Center,
                PlaceholderText{ project.project.folderName() },
                TooltipText{ L"Name the project. An empty name uses the folder name" }
            },
            m_workspace{ workspace },
            m_project{ project }
        {
            styleInputField(*this);
            setSavedText(Text{ project.project.name });
        }

        bool ProjectNameBox::saveText()
        {
            const std::wstring& name = text().plainText();
            if (!validateAndShowError(name, L"Enter the project name on one line."))
                return false;
            if (!m_workspace.renameProject(m_project, name, *this))
                return false;
            text() = Text{ m_project.project.name };
            return true;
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

        // Keep the choices in one column so a click refreshes the group.
        [[nodiscard]] StackPanel& addChoiceGroup(StackPanel& group)
        {
            return group.add<StackPanel>(Orientation::Vertical, Padding{ 0.0f });
        }

        // Indent the choices below their caption.
        [[nodiscard]] StackPanel& addChoiceGroup(StackPanel& group, const std::wstring_view caption)
        {
            group.add<Label>(Text{ caption });
            return group.add<StackPanel>(Orientation::Vertical, Padding{ k_choiceIndent, 0.0f });
        }

        void addRadioChoice(StackPanel& group, const std::wstring_view caption,
            const std::wstring_view tooltip, ChoicePredicate isSelected, ChoiceCallback onSelect,
            ChoicePredicate isEnabled = {})
        {
            group.add<RadioButton>(
                caption,
                TooltipText{ tooltip },
                leftAlignedChoicePadding(group),
                HorizontalAlign::Left
            ).bindChoice(isSelected, onSelect, RepeatChoice::Skip, isEnabled);
        }
    }

    // **The page stands through a scan of its project.** A scan shows the surface again, and the
    // browser keeps the selected tab's options page while it does - see SurfaceBrowser - so a
    // button writes what came of it onto the page once the work is done. The project's own rows
    // stand under the page's title with no group of their own; the groups follow.
    void buildProjectOptions(AppMenuPage& page, Workspace& workspace, OpenProject& project)
    {
        StackPanel& group = page.addGroup(L"Project name");
        group.add<ProjectNameBox>(workspace, project);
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
        Label& lastScanLabel = scanRow.add<Label>(
            lastScanText(project),
            WordWrap::No,
            VerticalAlign::Center
        );
        const auto refreshScanTime = [&project, &lastScanLabel]() {
            lastScanLabel.setDisplayText(lastScanText(project), InvalidationScope::Layout);
        };

        scanRow.add<FlexSpacer>();
        scanRow.add<Button>(
            L"Rescan",
            VerticalAlign::Center,
            TooltipText{ L"Scan the source folders for changes" },
            Button::OnClick{ [&workspace, &project, refreshScanTime](ClickEvent&) {
                workspace.rescanProject(project);
                refreshScanTime();
            } }
        );

        sources.connectEvent([refreshScanTime](SourceChangeEvent&) {
            refreshScanTime();
        });


        StackPanel& scanOptions = page.addGroup(L"Scan options");
        StackPanel& scanModeChoices = addChoiceGroup(scanOptions, L"Read sources as");
        addRadioChoice(scanModeChoices, L"Any C++ and Delphi",
            L"Anyone's C++ and Delphi files",
            [&project]() {
                return project.project.mode == ScanMode::AnyCppAndDelphi;
            },
            [&workspace, &project, refreshScanTime]() {
                workspace.setScanMode(project, ScanMode::AnyCppAndDelphi);
                refreshScanTime();
            });
        addRadioChoice(scanModeChoices, L"ClaFi modules",
            L"Module interfaces and implementation units that adhere ClaFi declaration routines",
            [&project]() {
                return project.project.mode == ScanMode::ClaFiModules;
            },
            [&workspace, &project, refreshScanTime]() {
                workspace.setScanMode(project, ScanMode::ClaFiModules);
                refreshScanTime();
            });
        StackPanel& hintChoices = addChoiceGroup(scanOptions, L"Hints format");
        addRadioChoice(hintChoices, L"Every recognizable comment",
            L"Takes the whole comment above a declaration, however it is written, as its hint",
            [&project]() {
                return project.project.hints.format == HintFormat::AnyComment;
            },
            [&workspace, &project, refreshScanTime]() {
                HintRules rules = project.project.hints;
                rules.format = HintFormat::AnyComment;
                workspace.setHintRules(project, rules);
                refreshScanTime();
            });
        addRadioChoice(hintChoices, L"Only comments starting with ///",
            L"Takes a comment as a hint only where it opens with three slashes",
            [&project]() {
                return project.project.hints.format == HintFormat::TripleSlash;
            },
            [&workspace, &project, refreshScanTime]() {
                HintRules rules = project.project.hints;
                rules.format = HintFormat::TripleSlash;
                workspace.setHintRules(project, rules);
                refreshScanTime();
            });
        hintChoices.add<CheckBox>(
            L"Use SeeLinks syntax",
            seeLinksTooltip(),
            leftAlignedChoicePadding(hintChoices),
            HorizontalAlign::Left
        ).bindChoice([&project]() {
            return project.project.hints.seeLinks;
        }, [&workspace, &project, refreshScanTime]() {
            HintRules rules = project.project.hints;
            rules.seeLinks = !rules.seeLinks;
            workspace.setHintRules(project, rules);
            refreshScanTime();
        }, { .refresh = ChoiceRefresh::Self });

        StackPanel& edits = page.addGroup(L"Edit hints");
        StackPanel& editChoices = addChoiceGroup(edits);
        addRadioChoice(editChoices, L"Not allowed",
            L"Hints are read, and never written back",
            [&project]() {
                return project.project.edits == HintEdits::None;
            },
            [&workspace, &project]() {
                workspace.setHintEdits(project, HintEdits::None);
            });
        addRadioChoice(editChoices, L"Directly to the source tree (no undo)",
            L"A hint edited on a page is written into its source file at once",
            [&project]() {
                return project.project.writesHints();
            },
            [&workspace, &project]() {
                workspace.setHintEdits(project, HintEdits::Direct);
            });
    }

    // SourceList

    namespace
    {
        SourceList::SourceList(const CreateParams& params, Workspace& workspace,
            OpenProject& project)
            :
            Grids::Grid{
                params,
                FocusPolicy::Parent,
                Grids::GridLines::Horizontal,
                ItemDragMode::ReorderSiblings
            },
            m_workspace{ workspace },
            m_project{ project }
        {
            columns().add(Tag{ SourceColumn::Path }, Grids::ColumnWidthMode::Fill,
                EditorAccess::Editable);
            columns().add(Tag{ SourceColumn::Browse }, Grids::CellHighlightMode::Control);
            columns().add(Tag{ SourceColumn::Subfolders });
            columns().add(Tag{ SourceColumn::Remove });
            m_rowRemovalTimer.onTick(this, &SourceList::removeQueuedRows);
            for (const ProjectSource& source : m_project.project.sources)
                m_sourceRows.push_back(&add<SourceRow>(*this, source.written));
            m_sourceRows.push_back(&add<SourceRow>(*this, std::wstring{}));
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

        void SourceList::addEmptySourceRow()
        {
            m_sourceRows.push_back(&add<SourceRow>(*this, std::wstring{}));
            invalidateFormAlign();
        }

        void SourceList::scheduleRowRemoval(SourceRow& row)
        {
            if (std::ranges::find(m_rowsPendingRemoval, &row) != m_rowsPendingRemoval.end())
                return;
            m_rowsPendingRemoval.push_back(&row);
            m_rowRemovalTimer.post();
        }

        // The empty row stays last, so the selection can always move to the next row.
        void SourceList::removeQueuedRows()
        {
            SourceRows rowsToRemove{};
            std::swap(rowsToRemove, m_rowsPendingRemoval);
            for (SourceRow* row : rowsToRemove)
            {
                m_workspace.removeSource(m_project, row->writtenPath());
                const SourceRows::iterator next =
                    m_sourceRows.erase(std::ranges::find(m_sourceRows, row));
                const bool hadFocusOrSelection = row->containsNested(Input::focusHolder())
                    || descriptor().selectedRow() == row;
                row->deleteSelf();
                if (hadFocusOrSelection)
                    selectCell(**next, &column(SourceColumn::Path));
            }
            invalidateFormAlign();
            emitSourceChange();
        }

        bool SourceList::defaultCanDragItem(Control& item)
        {
            if (!Grids::Grid::defaultCanDragItem(item))
                return false;
            return !static_cast<const SourceRow&>(item).isEmptySourceRow();
        }

        void SourceList::itemsReordered(ItemReorderEvent&)
        {
            SourceRows reorderedRows{};
            std::vector<std::wstring_view> orderedSourcePaths{};
            reorderedRows.reserve(m_sourceRows.size());
            orderedSourcePaths.reserve(m_sourceRows.size());
            for (SourceRow& row : controlsAs<SourceRow>())
            {
                reorderedRows.push_back(&row);
                if (!row.isEmptySourceRow())
                    orderedSourcePaths.push_back(row.writtenPath());
            }
            m_sourceRows = std::move(reorderedRows);
            m_workspace.orderSources(m_project, orderedSourcePaths);
            emitSourceChange();
        }
    }

    // SourceRow

    namespace
    {
        SourceRow::SourceRow(const CreateParams& params, Grids::GridDescriptor& descriptor,
            SourceList& list, std::wstring source)
            :
            Grids::RowContainer{ params, descriptor },
            m_sourceList{ list },
            m_writtenPath{ std::move(source) }
        {
            m_folderSuggestions.setBaseFolder(m_sourceList.project().project.folder);
            addControl<Button>(
                m_sourceList.column(SourceList::SourceColumn::Browse),
                k_browseText,
                VerticalAlign::Center,
                HorizontalTextAnchor::Center,
                VerticalTextAnchor::Center,
                TooltipText{ k_browseTooltip },
                makeOnEvent<ClickEvent>(this, &SourceRow::browseForSourceFolder)
            );
            connectEvent(this, &SourceRow::acceptPathEdit);
            if (!isEmptySourceRow())
                addSubfolderAndRemoveControls();
        }

        void SourceRow::addSubfolderAndRemoveControls()
        {
            addControl<CheckBox>(
                m_sourceList.column(SourceList::SourceColumn::Subfolders),
                L"Include subfolders",
                VerticalAlign::Center,
                TooltipText{ L"Scan this folder recursively" },
                styleMetrics(indices().listItem).padding
            ).bindChoice([this]() {
                return m_sourceList.readsSubfolders(m_writtenPath);
            }, [this](ClickEventBase& event) {
                m_sourceList.workspace().setIncludeSubfolders(m_sourceList.project(), m_writtenPath,
                    !m_sourceList.readsSubfolders(m_writtenPath));
                event.control->invalidateState();
                m_sourceList.emitSourceChange();
            });
            addControl<ToolButton>(
                m_sourceList.column(SourceList::SourceColumn::Remove),
                L"Remove",
                FixedSize{ k_removeSize },
                ButtonLayout::IconOnly,
                IconSize{ k_removeMark },
                VerticalAlign::Center,
                ButtonBase::OnDrawIcon{ Icons::XMark::draw },
                TooltipText{ L"Remove source" },
                Button::OnClick{ [this](ClickEvent&) {
                    m_sourceList.scheduleRowRemoval(*this);
                } }
            );
            invalidateFormAlign();
        }

        bool SourceRow::isPathColumn(const Grids::Column& column) const
        {
            return column.tag() == SourceList::SourceColumn::Path;
        }

        void SourceRow::getCellText(const Grids::Column& column, Text& text)
        {
            if (!isPathColumn(column))
            {
                Grids::RowContainer::getCellText(column, text);
                return;
            }
            if (isEmptySourceRow())
                text << ColoredText{ InkGrade::Muted, k_stubText };
            else
                text << appContext().fileLink(
                    m_sourceList.project().project.readSource(m_writtenPath));
        }

        void SourceRow::getCellEditorText(Grids::GetCellEditorTextEvent& event)
        {
            if (!isPathColumn(event.column()))
            {
                Grids::RowContainer::getCellEditorText(event);
                return;
            }
            event.text = Text{ m_writtenPath };
            event.suggestionProvider = &m_folderSuggestions;
            event.stopPropagation();
        }

        // Clearing a path removes the folder. The empty row stays in place.
        void SourceRow::acceptPathEdit(Grids::AcceptCellTextEvent& event)
        {
            if (!isPathColumn(event.column()))
                return;
            event.stopPropagation();
            const std::wstring enteredPath{ trimmed(event.text().plainText()) };
            if (enteredPath.empty())
            {
                if (!isEmptySourceRow())
                    m_sourceList.scheduleRowRemoval(*this);
                return;
            }
            const std::wstring refusal = trySetSourcePath(enteredPath);
            if (!refusal.empty())
                event.refuse(refusal);
        }

        std::wstring SourceRow::trySetSourcePath(const std::wstring_view written)
        {
            Workspace& workspace = m_sourceList.workspace();
            OpenProject& project = m_sourceList.project();
            const bool wasEmptyRow = isEmptySourceRow();
            std::wstring refusal = wasEmptyRow
                ? workspace.addSource(project, written)
                : workspace.replaceSource(project, m_writtenPath, written);
            if (!refusal.empty())
                return refusal;
            m_writtenPath = written;
            invalidate();
            if (wasEmptyRow)
            {
                addSubfolderAndRemoveControls();
                m_sourceList.addEmptySourceRow();
            }
            m_sourceList.emitSourceChange();
            return {};
        }

        // A folder refused - one read already - is said at the row, the way a box would say it.
        void SourceRow::browseForSourceFolder()
        {
            const Project& project = m_sourceList.project().project;
            std::filesystem::path initialFolder = project.folder;
            if (!isEmptySourceRow())
                initialFolder = project.readSource(m_writtenPath);
            else if (!project.sources.empty())
                initialFolder = project.readSource(project.sources.back().written);
            const std::optional<std::filesystem::path> selectedFolder =
                pickFolder(form(), k_pickTitle, std::move(initialFolder));
            if (!selectedFolder)
                return;
            const std::wstring refusal = trySetSourcePath(project.writtenSource(*selectedFolder));
            if (!refusal.empty())
                ContextMessage::show(*this, Icons::messageText(MessageIcon::Error, refusal));
        }
    }
}
