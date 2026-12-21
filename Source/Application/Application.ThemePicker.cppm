export module ClaFi.App.ThemePicker;

import ClaFi.App.ThemeIcon;
import ClaFi.Application.ThemesManager;

import ClaFi.Documents.Folder;

import ClaFi.Controls.ComboBox;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.Stack;

import ClaFi.Core.Foundation;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi
{
    using namespace Controls;

    // A theme the picker lists: the colors its item is drawn from, and the path it is stated by.
    export struct ThemeEntry
    {
        ThemeIconColors iconColors{};
        std::wstring path;
    };

    // The picker's own list, held by a base so that it stands before the ComboBox reading it.
    export class ThemeItems
    {
    protected:
        TextItems m_themeItems{};
    };

    // The themes available in Settings. See Application
    export class ThemePicker : private ThemeItems, public ComboBox,
        public Documents::DocumentsFolder::IListener
    {
    public:
        template<typename... Args>
        explicit ThemePicker(const CreateParams& params, ThemesManager& themes, Args&&... args);
        ~ThemePicker() override;
    public:
        [[nodiscard]] std::wstring_view diagnosticText() const override { return L"ThemePicker"; }
        // The selected theme path, or an empty string when no theme is selected.
        [[nodiscard]] std::wstring selectedThemePath() const;
        void setSelectedThemePath(std::wstring_view path);
        void rebuild();
    protected:
        void documentsFolderChanged() override;
        void showDropdown(Control& initiator) override;
    private:
        using ThemeEntries = std::vector<ThemeEntry>;
    private:
        void listenToThemeFolders(bool listen);
        void previewTheme(std::wstring_view path);
        [[nodiscard]] const ThemeEntry& entryOf(const TextItem&) const;
        [[nodiscard]] std::optional<std::size_t> findThemeIndex(std::wstring_view path) const;
        void addTheme(const AppTheme&, std::wstring_view path, std::wstring_view name);
    private:
        // Every theme the list holds, in the order it lists them. An item's tag is its index
        // here, so an item answers the theme it was built from.
        ThemeEntries m_themes{};
        ThemesManager& m_manager;
        bool m_themeFoldersChanged{ false };
    };


    //-----------------------------------------------------------------------------


    // The size a theme is drawn at, on the face and on every item of the list.
    constexpr float k_themeIconExtent{ 24.0f };
    export constexpr IconSize k_themeIconSize{ k_themeIconExtent, k_themeIconExtent };
    constexpr DropdownItemIconSize k_themeItemIconSize{ k_themeIconExtent, k_themeIconExtent };
    // The most a lane of the list takes before it turns a second, the themes spread evenly
    // over the lanes that many needs.
    constexpr std::size_t k_themesPerLane{ 10 };

    // ThemePicker

    template<typename... Args>
    ThemePicker::ThemePicker(const CreateParams& params, ThemesManager& themes, Args&&... args)
        :
        ThemeItems{},
        ComboBox{
            params,
            m_themeItems,
            // **A theme is a picture before it is a name**, so the face and every item carry one.
            // Said ahead of the caller's own props, which are read after these and stand in
            // their place - see Props::get.
            ButtonLayout::IconLeft,
            k_themeIconSize,
            DropdownItemLayout{ ButtonLayout::IconLeft },
            k_themeItemIconSize,
            DropdownLaneSize{ k_themesPerLane, LaneSizing::UpTo },
            std::forward<Args>(args)...
        },
        m_manager{ themes }
    {
        listenToThemeFolders(true);

        onDrawItemIcon([this](DrawItemIconEvent& event) {
            drawThemeIcon(event, entryOf(event.item()).iconColors);
        });
        // **Tried on, not stated.** The theme is taken directly rather than through the config
        // node, so nothing is written for a theme the user is only looking at.
        onItemPreview([this](ComboBox::ItemPreviewEvent& event) {
            previewTheme(entryOf(event.item()).path);
        });

        rebuild();
    }

}
