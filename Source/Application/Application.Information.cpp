module ClaFi.App.Information;

import ClaFi.App.Settings;

import ClaFi.Controls.Button;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.FoldingTextBox;
import ClaFi.Controls.Spacer;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TextBox;

import ClaFi.Icons.MessageIcons;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.Foundation;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.UpdateCheck;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi
{
    using namespace Controls;

    Text builtWithClaFi()
    {
        return Text{ L"Built with ", LinkText{
            L"https://github.com/clafi-fw/cpp/releases/tag/ClaFi-v" CLAFI_FRAMEWORK_VERSION,
            L"ClaFi " CLAFI_FRAMEWORK_VERSION } };
    }

    namespace
    {
        [[nodiscard]] Text appTitleText(const AppContext&);
        // What the check found.
        [[nodiscard]] Text updateStatusText(const UpdateCheck&);
        [[nodiscard]] Text lastCheckAgeText(const UpdateCheck&, std::chrono::sys_seconds now);
        [[nodiscard]] Text aboutText(const AppContext&, AppElementNames themeRequirements,
            FoldBlocks&);
        // Appends a plain paragraph, every web address in it made a link.
        void appendParagraphWithLinks(Text&, std::wstring_view paragraph);
        // The address as the page shows it - the scheme left out.
        [[nodiscard]] std::wstring_view websiteLabel(std::wstring_view address);

        constexpr std::wstring_view k_httpsPrefix{ L"https://" };
        constexpr Padding k_pagePadding{ 12.0f };
        constexpr Spacing k_pageSpacing{ 10.0f };
        constexpr TextSpaceBefore k_paragraphGap{ 6.0f };
        constexpr float k_descriptionMeasureWidth{ 400.0f };
        constexpr float k_versionGap{ 8.0f };
        constexpr MinSize k_updateControlMinSize{ 136.0f, 0.0f };

        class AboutBox : public FoldingTextBox
        {
        public:
            AboutBox(const CreateParams&, AppElementNames themeRequirements);
        protected:
            [[nodiscard]] const FoldBlocks& foldBlocks() const override { return m_blocks; }
            ScaledSize calculateContent(AlignEvent&) override;
        private:
            FoldBlocks m_blocks{};
        };

        AboutBox::AboutBox(const CreateParams& params, const AppElementNames themeRequirements)
            :
            FoldingTextBox{
                params,
                themeRequirements.empty() ? GutterStyle::None : GutterStyle::Chevrons,
                ReadOnly::Yes,
                Padding{ 0.0f }
            }
        {
            text() = aboutText(params.appContext(), themeRequirements, m_blocks);
            if (!m_blocks.empty())
            {
                collapseBlocks();
            }
        }

        ScaledSize AboutBox::calculateContent(AlignEvent& event)
        {
            const float availableWidth = textWidthLimit(event);
            if (!isFormMeasuringPlacement() && availableWidth != k_maxFloat)
            {
                return FoldingTextBox::calculateContent(event);
            }

            const float width = std::min(availableWidth, event.scale(k_descriptionMeasureWidth));
            ScaledSize size = measureOwnText(event, { width, event.maxContentHeight() });
            size.x = std::min(size.x, width);
            return size;
        }
    }

    // InformationPage

    InformationPage::InformationPage(const CreateParams& params, const InformationPageOptions& options)
        :
        StackPanel{
            params,
            Orientation::Vertical,
            k_pagePadding,
            k_pageSpacing
        }
    {
        add<TextBox>(
            ReadOnly::Yes,
            Padding{ 0.0f },
            appTitleText(params.appContext())
        );
        if (appContext().updateCheck().isConfigured())
        {
            addUpdateRows(options);
        }
        add<AboutBox>(options.showThemeCompatibility
            ? appContext().elements().themeRequirements()
            : AppElementNames{});
    }

    void InformationPage::addUpdateRows(const InformationPageOptions& options)
    {
        StackPanel& updateSection = add<StackPanel>(
            Elements::Section,
            Orientation::Vertical,
            VerticalAlign::Top,
            Padding{ 8.0f },
            k_pageSpacing
        );
        StackPanel& statusRow = updateSection.add<StackPanel>(
            Orientation::Horizontal,
            k_pageSpacing
        );
        m_updateStatusBox = &statusRow.add<TextBox>(
            ReadOnly::Yes,
            Padding{ 0.0f },
            VerticalAlign::Center
        );
        statusRow.add<FlexSpacer>();
        m_checkForUpdatesButton = &statusRow.add<Button>(
            k_updateControlMinSize,
            VerticalAlign::Center
        );
        StackPanel& lastCheckRow = updateSection.add<StackPanel>(
            Orientation::Horizontal,
            k_pageSpacing
        );
        m_lastCheckAgeBox = &lastCheckRow.add<TextBox>(
            ReadOnly::Yes,
            Padding{ 0.0f },
            VerticalAlign::Center
        );
        lastCheckRow.add<FlexSpacer>();
        m_checkAutomaticallyBox = &lastCheckRow.add<CheckBox>(
            L"Check automatically",
            TooltipText{ options.automaticUpdateTooltip },
            k_updateControlMinSize,
            VerticalAlign::Center
        );
        // Grayed while the question is out, so a second press cannot ask it twice.
        m_checkForUpdatesButton->bindEnabled([this]() {
            return appContext().updateCheck().state() != UpdateState::Checking;
        });
        m_checkForUpdatesButton->onClick(&appContext().updateCheck(), &UpdateCheck::start);
        m_checkAutomaticallyBox->bindChoice([this]() {
            return appContext().updateCheck().automaticChecksEnabled();
        }, [this, savesOnAccept = options.savesSettingsOnAccept]() {
            UpdateCheck& updates = appContext().updateCheck();
            const bool turningOn = !updates.automaticChecksEnabled();
            if (turningOn && !savesOnAccept && !appContext().configFolderExists())
            {
                if (!allowSettingsStorage(*m_checkAutomaticallyBox))
                    return;
            }
            updates.setAutomaticChecksEnabled(turningOn);
            m_checkAutomaticallyBox->invalidateState();
        });
        m_updateCheckConnection = appContext().updateCheck().onChange(
            [this](UpdateCheckEvent&) {
                refreshUpdateRows();
                invalidateFormAlign();
            });
        refreshUpdateRows();
    }

    // **The age is worked out here and nowhere else** - when the page is built, which is every time
    // the menu opens, and when the check moves. It does not tick while the menu stays open.
    void InformationPage::refreshUpdateRows()
    {
        const UpdateCheck& updates = appContext().updateCheck();
        const std::chrono::sys_seconds now =
            std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
        m_updateStatusBox->text() = updateStatusText(updates);
        m_lastCheckAgeBox->text() = lastCheckAgeText(updates, now);
        m_checkForUpdatesButton->text() = Text{
            TextAlign::Center,
            updates.state() == UpdateState::Failed ? L"Try again" : L"Check for updates"
        };
        m_checkForUpdatesButton->invalidateState();
    }

    // appTitleText, updateStatusText, lastCheckAgeText, aboutText

    namespace
    {
        Text appTitleText(const AppContext& context)
        {
            Text text{ StyledText{ TextStyles::Title, context.appName() } };
            if (!context.version().empty())
            {
                text << Space{ k_versionGap };
                text << ColoredText{ InkGrade::Muted, L"Version ", context.version() };
            }
            return text;
        }

        // **A newer release is linked from the status line** - the address in full would run under
        // the button at the page's usual width.
        Text updateStatusText(const UpdateCheck& updates)
        {
            Text words{};
            switch (updates.state())
            {
                case UpdateState::Unchecked:
                    words << L"No update check yet";
                    break;
                case UpdateState::Checking:
                    words << L"Checking for updates\u2026";
                    break;
                case UpdateState::Latest:
                    words << L"You're up to date";
                    break;
                case UpdateState::Newer:
                    break;
                case UpdateState::Failed:
                    words << Icons::messageText(MessageIcon::Error, L"Could not check for updates. ")
                        << updates.failureMessage();
                    break;
            }
            if (!updates.newerVersion().empty())
            {
                if (!words.empty())
                {
                    words << k_endLine;
                }
                words << LinkText{ updates.newerReleaseUrl(), L"Version ",
                    updates.newerVersion(), L" is available" };
            }
            return Text{ StyledText{ TextStyles::SubHeading, words } };
        }

        Text lastCheckAgeText(const UpdateCheck& updates, const std::chrono::sys_seconds now)
        {
            const UpdateCheck::OptionalCheckTime answeredAt = updates.lastSuccessfulCheckAt();
            std::wstring age = answeredAt ? formatTimeAgo(*answeredAt, now) : L"Never";
            uppercaseFirst(age);
            return Text{ StyledText{ TextStyles::SubBody, L"Last checked: ", age } };
        }

        Text aboutText(const AppContext& context, const AppElementNames themeRequirements,
            FoldBlocks& blocks)
        {
            Text text{};
            auto nextParagraph = [&](TextSpaceBefore spacing) -> Text& {
                if (!text.empty())
                {
                    text << k_endLine << spacing;
                }
                return text;
            };
            text << ColoredText{ InkGrade::Muted, context.publisher() };
            if (!context.site().empty())
            {
                nextParagraph({ 0.0f }) << LinkText{
                    std::wstring{ context.site() }, websiteLabel(context.site()) };
            }
            if (!context.description().empty())
            {
                nextParagraph(k_paragraphGap) << context.description();
            }
            for (const std::wstring& paragraph : context.information())
            {
                if (!paragraph.empty())
                {
                    appendParagraphWithLinks(nextParagraph(k_paragraphGap), paragraph);
                }
            }
            if (!themeRequirements.empty())
            {
                nextParagraph(k_paragraphGap) << StyledText{ TextStyles::SubHeading, L"Theme compatibility" };
                const std::size_t themeHeadingLineIndex = static_cast<std::size_t>(
                    std::ranges::count(text.plainText(), k_endLine));
                nextParagraph({ 0.0f }) << themeRequirements.front();
                for (const std::wstring_view name : themeRequirements.subspan(1))
                {
                    text << L", " << name;
                }
                blocks.push_back({
                    .openingLineIndex = themeHeadingLineIndex,
                    .closingLineIndex = themeHeadingLineIndex + 1,
                });
            }
            nextParagraph(k_paragraphGap) << builtWithClaFi();
            return text;
        }

        // An address runs from its scheme to the next blank; punctuation closing the sentence
        // around it stays in the text.
        void appendParagraphWithLinks(Text& text, const std::wstring_view paragraph)
        {
            // Punctuation a sentence closes with, a closing guillemet last.
            constexpr std::wstring_view k_trailingLinkPunctuation = L".,;:)\u00BB\"'";
            std::size_t pos = 0;
            while (pos < paragraph.size())
            {
                const std::size_t start = paragraph.find(k_httpsPrefix, pos);
                if (start == std::wstring_view::npos)
                    break;
                std::size_t end = paragraph.find(L' ', start);
                if (end == std::wstring_view::npos)
                    end = paragraph.size();
                while (end > start
                    && k_trailingLinkPunctuation.find(paragraph[end - 1])
                        != std::wstring_view::npos)
                    --end;
                const std::wstring_view address = paragraph.substr(start, end - start);
                text << paragraph.substr(pos, start - pos);
                text << LinkText{ std::wstring{ address }, address };
                pos = end;
            }
            text << paragraph.substr(pos);
        }

        std::wstring_view websiteLabel(const std::wstring_view address)
        {
            if (address.starts_with(k_httpsPrefix))
                return address.substr(k_httpsPrefix.size());
            return address;
        }
    }
}
