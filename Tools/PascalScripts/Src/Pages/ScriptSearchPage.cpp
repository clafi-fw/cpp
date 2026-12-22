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
            ScaledSize measurePreviewText(const FormContext&, const Grids::Column&);
        private:
            Text m_previewText{};
            TextRange m_previewMatchRange{};
            TextLayout m_previewLayout{};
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
                m_previewText << ColoredText{ InkGrade::Muted, k_fileNamePrefix };
                m_previewMatchRange.start += k_fileNamePrefix.size();
            }
            m_previewText.appendMarked(lineText, matchRangeInLine,
                TextLayer{ .fields{ .fontWeight = FontWeight::Bold, .ink = InkWell::spotInk() } });
            m_previewLayout.setText(m_previewText);
            m_previewLayout.setWrap(false);

            onGetCellText([this, fileName, lineNumber, columnNumber]
                (Grids::GetCellTextEvent& event) {
                switch (event.column().tag().get<MatchColumn>())
                {
                    case MatchColumn::Preview:
                        event.text() << m_previewText;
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
            return { 0.0f, measurePreviewText(context, column).y };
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

            const ScaledSize size = measurePreviewText(event.formContext(), column);
            const float width = bounds.width();
            const float overrun = std::max(0.0f, size.x - width);
            const float fadeWidth = std::min(event.scaleF(k_lineFadeWidth), width * 0.25f);
            float offset = 0.0f;
            float leftFade = 0.0f;
            float rightFade = lineFadeSpan(overrun, fadeWidth);
            if (overrun > 0.0f)
            {
                const float start = m_previewLayout.getCaretRect(
                    { m_previewMatchRange.start, false }).left;
                const float end = m_previewLayout.getCaretRect(
                    { m_previewMatchRange.end(), true }).left;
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
            m_previewLayout.setBoundsAndScale(size.ceiled(), event.scaleFactor());
            {
                const Graphics::ScopedCanvasClip clipScope{ event.canvas(), bounds };
                m_previewLayout.draw(event.controlContext(), origin);
            }

            const Color surface = event.controlContext().surfaceRgb();
            if (leftFade > 0.0f)
                event.canvas().fadeEdge(bounds, CornerRadii::Square(), RectSide::Left, leftFade, surface);
            if (rightFade > 0.0f)
                event.canvas().fadeEdge(bounds, CornerRadii::Square(), RectSide::Right, rightFade, surface);
        }

        ScaledSize MatchRow::measurePreviewText(const FormContext& context,
            const Grids::Column& column)
        {
            const std::uint64_t generation = textEngine().layoutGeneration();
            if (m_layoutGeneration != generation)
            {
                m_previewLayout.invalidate();
                m_layoutGeneration = generation;
            }
            m_previewLayout.setFormat(&cellTextFormat(column));
            m_previewLayout.setBoundsAndScale({ k_maxFloat, k_maxFloat }, context.scaleFactor());
            return m_previewLayout.calculatedDimensions();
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
            m_folderMatchSummaries[storage.folder].historyPagePath =
                Documents::pagePathOfDocument(storage.id);
            for (const std::filesystem::path& path : storage.folder->filesInTree())
            {
                const std::wstring relative = path.lexically_relative(storage.folder->directory()).generic_wstring();
                m_scriptFiles.push_back({ storage.folder, path, relative });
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
        while (m_nextFileIndex < m_scriptFiles.size())
        {
            searchFile(m_nextFileIndex);
            ++m_nextFileIndex;
            if (m_nextFileIndex < m_scriptFiles.size()
                && std::chrono::steady_clock::now() >= deadline)
            {
                m_searchTimer.start(MilliSeconds{ 1u });
                return;
            }
        }
        m_isSearchFinished = true;
        selectMatchByIndex(m_currentMatchIndex);
    }

    void ScriptSearchPage::searchFile(const std::size_t fileIndex)
    {
        ScriptFile& file = m_scriptFiles[fileIndex];
        const std::size_t firstMatchIndex = m_matchLocations.size();
        appendSourceMatches(fileIndex, file.relativePath, true);
        if (std::optional<std::wstring> script = readScriptText(file.fileSystemPath))
        {
            appendSourceMatches(fileIndex, *script, false);
            if (!m_sourceMatchRanges.empty())
            {
                file.fullScriptText = std::move(*script);
            }
        }
        file.matchCount = m_matchLocations.size() - firstMatchIndex;
        m_folderMatchSummaries.at(file.folder).matchCount += file.matchCount;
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
            m_matchLocations.push_back({ fileIndex, range, inRelativePath ? 0 : lineNumber,
                range.start - lineStart + 1, lineStart + line.text.size() });
        }
    }

    void ScriptSearchPage::selectMatchByIndex(const std::size_t matchIndex)
    {
        m_currentMatchIndex = matchIndex;
        if (!m_isSearchFinished)
        {
            return;
        }
        const std::size_t total = m_matchLocations.size();
        m_currentMatchIndex = total ? std::min(matchIndex, total - 1) : 0;
        const std::size_t firstMatchIndex =
            m_currentMatchIndex / k_matchesPerPage * k_matchesPerPage;
        const std::size_t pastLastMatchIndex = std::min(firstMatchIndex + k_matchesPerPage, total);
        const bool focusInResults = m_resultsPanel.containsNested(Input::focusDelegate());
        if (m_firstMatchIndexOnPage != firstMatchIndex)
        {
            m_firstMatchIndexOnPage = firstMatchIndex;
            rebuildResultsPage(firstMatchIndex, pastLastMatchIndex);
            Text status{ BoldText{ pageData().displayTitle() }, L"   " };
            if (total > k_matchesPerPage)
            {
                status << std::format(L"{}\u2013{} of {} hits",
                    firstMatchIndex + 1, pastLastMatchIndex, total);
            }
            else if (total)
            {
                status << std::format(L"{} {}", total, total == 1 ? L"hit" : L"hits");
            }
            else
            {
                status << L"No hits";
            }
            m_resultsStatusLabel.setDisplayText(std::move(status), InvalidationScope::Layout);
            m_previousPageButton.setVisible(firstMatchIndex != 0);
            m_nextPageButton.setVisible(pastLastMatchIndex < total);
            m_resultsScrollBox.resetScrollPosition();
        }
        if (total)
        {
            Grids::Row& row = *m_pageMatchRows[m_currentMatchIndex - firstMatchIndex];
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

    void ScriptSearchPage::rebuildResultsPage(const std::size_t firstMatchIndex,
        const std::size_t pastLastMatchIndex)
    {
        m_pageMatchRows.clear();
        m_resultsPanel.clearControls();
        if (firstMatchIndex == pastLastMatchIndex)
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
        std::wstring documentUrlPath;
        Grids::RowExpander* folderExpander{};
        Grids::RowExpander* fileExpander{};
        for (std::size_t i = firstMatchIndex; i < pastLastMatchIndex; ++i)
        {
            const MatchLocation& match = m_matchLocations[i];
            const ScriptFile& file = m_scriptFiles[match.fileIndex];
            if (lastFile != &file)
            {
                const Documents::DocumentsBrowserBase& browser = Documents::documentsBrowserOf(*this);
                documentUrlPath = browser.documentPath(*file.folder, file.relativePath);
                if (!lastFile || lastFile->folder != file.folder)
                {
                    const FolderMatchSummary& group = m_folderMatchSummaries.at(file.folder);
                    folderExpander = &grid.addExpander(
                        matchHeader(file.folder->name(), group.matchCount));
                    if (!group.historyPagePath.empty())
                        identifyHistoryControl(folderExpander->header(), group.historyPagePath);
                }
                fileExpander = &folderExpander->body().addExpander(
                    matchHeader(file.relativePath, file.matchCount));
                if (!documentUrlPath.empty())
                    identifyHistoryControl(fileExpander->header(), documentUrlPath);
                lastFile = &file;
            }

            const std::wstring_view source = match.lineNumber
                ? file.fullScriptText : file.relativePath;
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
            Grids::Row& row = fileExpander->body().add<MatchRow>(lineText, matchRangeInLine,
                file.relativePath, match.lineNumber, match.columnNumber);
            identifyHistoryControl(row,
                std::format(L"{}#{}:{}", documentUrlPath, match.lineNumber, match.columnNumber));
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
        grid.onSelectedCellChange([this, firstMatchIndex](Grids::SelectedCellChangeEvent& event) {
            const auto row = std::ranges::find(m_pageMatchRows,
                event.grid().descriptor().selectedRow());
            if (row != m_pageMatchRows.end())
            {
                const std::size_t matchIndex = firstMatchIndex
                    + static_cast<std::size_t>(row - m_pageMatchRows.begin());
                if (m_currentMatchIndex != matchIndex)
                {
                    m_currentMatchIndex = matchIndex;
                    m_onMatchSelectionChange();
                }
            }
        });
    }

    void ScriptSearchPage::openMatch(const std::size_t matchIndex, const KeyModifiers modifiers)
    {
        const MatchLocation& match = m_matchLocations[matchIndex];
        const ScriptFile& file = m_scriptFiles[match.fileIndex];
        Documents::DocumentsBrowserBase& browser = Documents::documentsBrowserOf(*this);
        const std::wstring documentUrlPath = browser.documentPath(*file.folder, file.relativePath);
        std::error_code error;
        if (documentUrlPath.empty()
            || !std::filesystem::is_regular_file(file.fileSystemPath, error))
        {
            ContextMessage::show(*this, Icons::fileErrorText(L"Could not open ",
                appContext().fileLink(file.fileSystemPath), error));
            return;
        }
        selectMatchByIndex(matchIndex);
        const Url url{ documentUrlPath, match.lineNumber
            ? std::format(L"{}:{}", match.range.start, m_query) : std::wstring{} };
        browser.openUrl(url, modifiers.alt
            ? Browser::OpenTarget::Background : Browser::OpenTarget::CurrentTabDeferred);
    }
}
