module PascalScripts_App.ScriptSearchPage;

import PascalScripts_App.Scripts;

import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;
import ClaFi.Documents.BasePage;
import ClaFi.Documents.List;
import ClaFi.Documents.Utils;

import ClaFi.Browser.Control;
import ClaFi.Controls.Button;
import ClaFi.Controls.Grids;
import ClaFi.Controls.Label;
import ClaFi.Controls.Stack;

import ClaFi.Icons.MessageIcons;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.ControlContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.TextEngine.Searcher;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Url;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace PascalScripts_App
{
    namespace
    {
        enum class MatchColumn
        {
            Preview,
            File,
            Line,
            Column
        };

        [[nodiscard]] HeaderText matchHeader(const std::wstring_view name, const std::size_t matchCount)
        {
            return HeaderText{ BoldText{ std::format(L"{} ({})", name, matchCount) } };
        }

        class MatchRow : public Grids::Row
        {
        public:
            MatchRow(const CreateParams&, Grids::GridDescriptor&, std::wstring_view lineText,
                TextRange matchRangeInLine, std::wstring_view fileName,
                std::size_t lineNumber, std::size_t columnNumber);
        protected:
            ScaledSize calculateCellContent(const FormContext&, const Grids::ScaledCellMetrics&,
                const Grids::Column&, float availableWidth) override;
            void paintCell(PaintEvent&, const FloatRect&, const Grids::Column&) override;
        private:
            ScaledSize measureLine(const FormContext&, const Grids::Column&);
        private:
            Text m_preview{};
            TextRange m_previewMatchRange{};
            TextLayout m_layout{};
            std::uint64_t m_layoutGeneration{};
        };

        MatchRow::MatchRow(const CreateParams& params, Grids::GridDescriptor& descriptor,
            const std::wstring_view lineText, const TextRange matchRangeInLine,
            const std::wstring_view fileName, const std::size_t lineNumber, const std::size_t columnNumber)
            :
            Row{ params, descriptor },
            m_previewMatchRange{ matchRangeInLine }
        {
            if (lineNumber == 0)
            {
                constexpr std::wstring_view k_fileNamePrefix = L"File name  ";
                m_preview << ColoredText{ InkGrade::Muted, k_fileNamePrefix };
                m_previewMatchRange.start += k_fileNamePrefix.size();
            }
            m_preview.appendMarked(lineText, matchRangeInLine,
                TextLayer{ .fields{ .fontWeight = FontWeight::Bold, .ink = InkWell::spotInk() } });
            m_layout.setText(m_preview);
            m_layout.setWrap(false);

            onGetCellText([this, fileName, lineNumber, columnNumber]
                (Grids::GetCellTextEvent& event) {
                switch (event.column().tag().get<MatchColumn>())
                {
                    case MatchColumn::Preview:
                        event.text() << m_preview;
                        break;
                    case MatchColumn::File:
                        event.text() << fileName;
                        break;
                    case MatchColumn::Line:
                        if (lineNumber)
                            event.text() << lineNumber;
                        break;
                    case MatchColumn::Column:
                        if (lineNumber)
                            event.text() << columnNumber;
                        break;
                }
            });
        }

        ScaledSize MatchRow::calculateCellContent(const FormContext& context,
            const Grids::ScaledCellMetrics& metrics, const Grids::Column& column,
            const float availableWidth)
        {
            if (column.tag() != Tag{ MatchColumn::Preview })
                return Row::calculateCellContent(context, metrics, column, availableWidth);

            // The Match column takes the space left by the file and coordinates.
            return { 0.0f, measureLine(context, column).y };
        }

        void MatchRow::paintCell(PaintEvent& event, const FloatRect& innerRect,
            const Grids::Column& column)
        {
            if (column.tag() != Tag{ MatchColumn::Preview })
            {
                Row::paintCell(event, innerRect, column);
                return;
            }
            const FloatRect bounds = cellTextBounds(column, innerRect);
            if (bounds.empty())
                return;

            const ScaledSize size = measureLine(event.formContext(), column);
            const float width = bounds.width();
            const float overrun = std::max(0.0f, size.x - width);
            const float fadeWidth = std::min(event.scaleF(k_lineFadeWidth), width * 0.25f);
            float offset = 0.0f;
            float leftFade = 0.0f;
            float rightFade = lineFadeSpan(overrun, fadeWidth);
            if (overrun > 0.0f)
            {
                const float start = m_layout.getCaretRect({ m_previewMatchRange.start, false }).left;
                const float end = m_layout.getCaretRect({ m_previewMatchRange.end(), true }).left;
                const auto [left, right] = std::minmax(start, end);
                if (right > width - rightFade)
                {
                    // Leave context at either edge when the hit fits. A longer hit opens at its start.
                    const float margin = std::min(fadeWidth, std::max(0.0f, width - (right - left)) * 0.5f);
                    offset = std::clamp(right + margin - width, 0.0f,
                        std::min(overrun, std::max(0.0f, left - margin)));
                    leftFade = lineFadeSpan(offset, fadeWidth);
                    rightFade = lineFadeSpan(overrun - offset, fadeWidth);
                    if (right - left < width)
                    {
                        leftFade = std::min(leftFade, left - offset);
                        rightFade = std::min(rightFade, std::max(0.0f, width + offset - right));
                    }
                }
            }
            FloatPoint origin = anchoredOrigin(bounds, size, column.cellTextAnchor());
            origin.x -= offset;
            m_layout.setBoundsAndScale(size.ceiled(), event.scaleFactor());
            {
                const Graphics::ScopedCanvasClip clipScope{ event.canvas(), bounds };
                m_layout.draw(event.controlContext(), origin);
            }

            const Color surface = event.controlContext().surfaceRgb();
            if (leftFade > 0.0f)
                event.canvas().fadeEdge(bounds, CornerRadii::Square(), RectSide::Left, leftFade, surface);
            if (rightFade > 0.0f)
                event.canvas().fadeEdge(bounds, CornerRadii::Square(), RectSide::Right, rightFade, surface);
        }

        ScaledSize MatchRow::measureLine(const FormContext& context, const Grids::Column& column)
        {
            const std::uint64_t generation = textEngine().layoutGeneration();
            if (m_layoutGeneration != generation)
            {
                m_layout.invalidate();
                m_layoutGeneration = generation;
            }
            m_layout.setFormat(&cellTextFormat(column));
            m_layout.setBoundsAndScale({ k_maxFloat, k_maxFloat }, context.scaleFactor());
            return m_layout.calculatedDimensions();
        }
    }

    void ScriptSearchPage::search(const std::wstring_view query,
        const Documents::StorageTiles& storages, std::function<void()> selectionChanged)
    {
        m_onMatchSelectionChange = std::move(selectionChanged);
        m_query = query;
        m_searcher.setQuery(query, SearchMode::Phrase);
        for (const Documents::StorageTile& storage : storages)
        {
            m_folderMatches[storage.folder].historyPagePath =
                Documents::pagePathOfDocument(storage.id);
            for (const std::filesystem::path& path : storage.folder->filesInTree())
            {
                const std::wstring relative = path.lexically_relative(storage.folder->directory()).generic_wstring();
                m_files.push_back({ storage.folder, path, relative });
            }
        }
        m_searchTimer.onTick(this, &ScriptSearchPage::searchNextBatch);
        m_searchTimer.post();
    }

    void ScriptSearchPage::moveToMatch(const bool forward)
    {
        if (completedMatchCount() == 0)
        {
            return;
        }
        selectMatchByIndex(forward ? (m_currentMatchIndex + 1) % completedMatchCount()
            : (m_currentMatchIndex == 0 ? completedMatchCount() - 1 : m_currentMatchIndex - 1));
    }

    void ScriptSearchPage::focusCurrentMatch()
    {
        if (!m_pageMatchRows.empty())
        {
            Grids::Row& row = *m_pageMatchRows[m_currentMatchIndex - *m_firstMatchIndexOnPage];
            row.reveal(m_resultsScrollBox);
            row.setFocus();
            row.scrollIntoViewOnAlign();
        }
    }

    std::optional<std::size_t> ScriptSearchPage::currentMatchIndex() const
    {
        return completedMatchCount() ? std::optional{ m_currentMatchIndex } : std::nullopt;
    }

    void ScriptSearchPage::searchNextBatch()
    {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds{ 8 };
        while (m_nextFileIndex < m_files.size())
        {
            searchFile(m_nextFileIndex);
            ++m_nextFileIndex;
            if (m_nextFileIndex < m_files.size() && std::chrono::steady_clock::now() >= deadline)
            {
                m_searchTimer.start(MilliSeconds{ 1u });
                return;
            }
        }
        m_searchFinished = true;
        selectMatchByIndex(m_currentMatchIndex);
    }

    void ScriptSearchPage::searchFile(const std::size_t fileIndex)
    {
        ScriptFile& file = m_files[fileIndex];
        const std::size_t firstMatch = m_matches.size();
        appendSourceMatches(fileIndex, file.relativePath, true);
        if (std::optional<std::wstring> script = readScriptText(file.path))
        {
            appendSourceMatches(fileIndex, *script, false);
            if (!m_sourceMatchRanges.empty())
            {
                file.matchedScriptText = std::move(*script);
            }
        }
        file.matchCount = m_matches.size() - firstMatch;
        m_folderMatches.at(file.folder).matchCount += file.matchCount;
    }

    void ScriptSearchPage::appendSourceMatches(const std::size_t fileIndex,
        const std::wstring_view source, const bool inRelativePath)
    {
        m_searcher.findMatches(source, m_sourceMatchRanges);
        std::wstring_view remaining = source;
        LineViews<wchar_t> line = takeLine(remaining, LineBreaks::LfOnly);
        std::size_t lineNumber = 1;
        std::size_t lineStart = 0;
        for (const TextRange range : m_sourceMatchRanges)
        {
            while (lineStart + line.text.size() < range.start && !line.separator.empty())
            {
                ++lineNumber;
                lineStart = source.size() - remaining.size();
                line = takeLine(remaining, LineBreaks::LfOnly);
            }
            m_matches.push_back({ fileIndex, range, inRelativePath ? 0 : lineNumber,
                range.start - lineStart + 1, lineStart + line.text.size() });
        }
    }

    void ScriptSearchPage::selectMatchByIndex(const std::size_t matchIndex)
    {
        m_currentMatchIndex = matchIndex;
        if (!m_searchFinished)
        {
            return;
        }
        const std::size_t total = m_matches.size();
        m_currentMatchIndex = total ? std::min(matchIndex, total - 1) : 0;
        const std::size_t first = m_currentMatchIndex / k_matchesPerPage * k_matchesPerPage;
        const std::size_t end = std::min(first + k_matchesPerPage, total);
        const bool focusInResults = m_resultsPanel.containsNested(Input::focusDelegate());
        if (m_firstMatchIndexOnPage != first)
        {
            m_firstMatchIndexOnPage = first;
            rebuildResultsPage(first, end);
            Text status{ BoldText{ pageData().displayTitle() }, L"   " };
            if (total > k_matchesPerPage)
            {
                status << std::format(L"{}\u2013{} of {} hits", first + 1, end, total);
            }
            else if (total)
            {
                status << std::format(L"{} {}", total, total == 1 ? L"hit" : L"hits");
            }
            else
            {
                status << L"No hits";
            }
            m_resultsStatusLabel.setDisplayText(std::move(status), TextRefresh::Layout);
            m_previousPageButton.setVisible(first != 0);
            m_nextPageButton.setVisible(end < total);
            m_resultsScrollBox.resetScrollPosition();
        }
        if (total)
        {
            Grids::Row& row = *m_pageMatchRows[m_currentMatchIndex - first];
            row.reveal(m_resultsScrollBox);
            Grids::Grid& grid = row.descriptor().owner();
            if (grid.descriptor().selectedRow() != &row)
            {
                grid.selectCell(row, &grid.columnByTag(Tag{ MatchColumn::Preview }),
                    ScrollIntoView::No);
            }
            setCurrentItem(row);
            if (focusInResults)
            {
                row.setFocus();
            }
            row.scrollIntoViewOnAlign();
        }
        m_onMatchSelectionChange();
    }

    void ScriptSearchPage::rebuildResultsPage(const std::size_t first, const std::size_t end)
    {
        m_pageMatchRows.clear();
        m_resultsPanel.clearControls();
        if (first == end)
        {
            return;
        }

        Grids::Grid& grid = m_resultsPanel.add<Grids::Grid>(Grids::ViewMode::Tree,
            Grids::GridLines::None, HorizontalAlign::Fill);
        m_resultsPanel.setNavigationReach(NavigationReach::No);
        grid.columns().add(Tag{ MatchColumn::Preview }, L"Match", Grids::ColumnWidthMode::Fill,
            Grids::MaxLines{ 1 }, EditorAccess::None);
        grid.columns().add(Tag{ MatchColumn::File }, L"File",
            Grids::MaxLines{ 1 }, EditorAccess::None);
        grid.columns().add(Tag{ MatchColumn::Line }, L"Line", TextAlign::Right, EditorAccess::None);
        grid.columns().add(Tag{ MatchColumn::Column }, L"Column",
            TextAlign::Right, EditorAccess::None);
        grid.addHeader();

        const ScriptFile* lastFile{};
        std::wstring path;
        Grids::RowExpander* folderBranch{};
        Grids::RowExpander* fileBranch{};
        for (std::size_t i = first; i < end; ++i)
        {
            const MatchLocation& match = m_matches[i];
            const ScriptFile& file = m_files[match.fileIndex];
            if (lastFile != &file)
            {
                const Documents::DocumentsBrowserBase& browser = Documents::documentsBrowserOf(*this);
                path = browser.documentPath(*file.folder, file.relativePath);
                if (!lastFile || lastFile->folder != file.folder)
                {
                    const FolderMatchSummary& group = m_folderMatches.at(file.folder);
                    folderBranch = &grid.addExpander(
                        matchHeader(file.folder->name(), group.matchCount));
                    if (!group.historyPagePath.empty())
                        identifyHistoryControl(folderBranch->header(), group.historyPagePath);
                }
                fileBranch = &folderBranch->body().addExpander(
                    matchHeader(file.relativePath, file.matchCount));
                if (!path.empty())
                    identifyHistoryControl(fileBranch->header(), path);
                lastFile = &file;
            }

            const std::wstring_view source = match.lineNumber
                ? file.matchedScriptText : file.relativePath;
            const std::size_t lineStart = match.range.start - (match.columnNumber - 1);
            std::wstring_view lineText = source.substr(lineStart, match.lineEndOffset - lineStart);
            if (match.lineNumber)
            {
                trim(lineText);
            }
            const std::size_t previewStart = static_cast<std::size_t>(lineText.data() - source.data());
            TextRange matchRangeInLine = match.range.overlap({ previewStart, lineText.size() });
            matchRangeInLine.start = matchRangeInLine.length
                ? matchRangeInLine.start - previewStart : 0;
            Grids::Row& row = fileBranch->body().add<MatchRow>(lineText, matchRangeInLine,
                file.relativePath, match.lineNumber, match.columnNumber);
            identifyHistoryControl(row,
                std::format(L"{}#{}:{}", path, match.lineNumber, match.columnNumber));
            row.onClick([this, i](ClickEvent& event) {
                if (!Input::mouse().active())
                    openMatch(i, event.modifiers);
            });
            row.onDoubleClick([this, i](DoubleClickEvent& event) {
                event.stopPropagation();
                openMatch(i, event.modifiers);
            });
            m_pageMatchRows.push_back(&row);
        }
        grid.onSelectedCellChange([this, first](Grids::SelectedCellChangeEvent& event) {
            const auto row = std::ranges::find(m_pageMatchRows,
                event.grid().descriptor().selectedRow());
            if (row != m_pageMatchRows.end())
            {
                const std::size_t index = first
                    + static_cast<std::size_t>(row - m_pageMatchRows.begin());
                if (m_currentMatchIndex != index)
                {
                    m_currentMatchIndex = index;
                    m_onMatchSelectionChange();
                }
            }
        });
    }

    void ScriptSearchPage::openMatch(const std::size_t index, const KeyModifiers modifiers)
    {
        const MatchLocation& match = m_matches[index];
        const ScriptFile& file = m_files[match.fileIndex];
        Documents::DocumentsBrowserBase& browser = Documents::documentsBrowserOf(*this);
        const std::wstring path = browser.documentPath(*file.folder, file.relativePath);
        std::error_code error;
        if (path.empty() || !std::filesystem::is_regular_file(file.path, error))
        {
            ContextMessage::show(*this, Icons::fileErrorText(L"Could not open ",
                appContext().fileLink(file.path), error));
            return;
        }
        selectMatchByIndex(index);
        const Url url{ path, match.lineNumber ? std::format(L"{}:{}", match.range.start, m_query)
            : std::wstring{} };
        browser.openUrl(url, modifiers.alt
            ? Browser::OpenTarget::Background : Browser::OpenTarget::CurrentTabDeferred);
    }
}
