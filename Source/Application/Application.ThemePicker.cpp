module ClaFi.App.ThemePicker;

import ClaFi.App.ApplicationProperties;
import ClaFi.App.ThemeIcon;

import ClaFi.Application.ThemesManager;

import ClaFi.Controls.ComboBox;
import ClaFi.Controls.TextItems;

import ClaFi.Core.Foundation;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Context.AppContext;

import ClaFi.Core.DomEngine;

// Dom::Value<std::wstring> picks its specialization off the scalar serializer declared here, so
// without this import the config node is an incomplete type wherever it is read.
import ClaFi.Core.Dom_StdSerializers;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi
{
    using namespace Controls;

    namespace
    {
        struct FileThemeSource
        {
            std::wstring_view root;
            std::wstring_view captionSuffix;
        };

        constexpr FileThemeSource k_fileThemeSources[] = {
            { ThemeRoots::AppExecutable, L" (Executable folder)" },
            { ThemeRoots::AppConfig, L" (App config)" },
            { ThemeRoots::User, L" (Publisher)" }
        };
    }

    // ThemePicker

    ThemePicker::~ThemePicker()
    {
        listenToThemeFolders(false);
    }

    std::wstring ThemePicker::selectedThemePath() const
    {
        if (const auto index = selectedItemIndex())
            return m_themes[*index].path;
        return {};
    }

    void ThemePicker::setSelectedThemePath(const std::wstring_view path)
    {
        auto index = findThemeIndex(path);
        if (!index)
            index = findThemeIndex(k_defaultThemePath);
        if (!index)
            return;
        setSelectedItemIndex(index.value());
    }

    void ThemePicker::rebuild()
    {
        const std::wstring configuredPath = appContext().themePath().get();

        m_themes.clear();
        m_themeItems.clear();

        const NamedTheme& defaultTheme = m_manager.defaultTheme();
        addTheme(defaultTheme.theme, k_defaultThemePath, defaultTheme.name);
        for (const NamedTheme& theme : m_manager.additionalThemes())
        {
            addTheme(theme.theme, themePathOf(ThemeRoots::App, theme.name), theme.name);
        }

        for (const FileThemeSource& source : k_fileThemeSources)
        {
            ThemeFolder* folder = m_manager.fileThemeFolder(source.root);
            if (!folder)
            {
                continue;
            }
            for (const UserThemePtr& theme : folder->userThemes())
            {
                if (m_manager.offersTheme(source.root, *theme))
                {
                    const std::wstring name = theme->path().stem().wstring();
                    const std::wstring path = themePathOf(source.root, name);
                    addTheme(theme->theme(), path, std::wstring{ name }.append(source.captionSuffix));
                }
            }
        }

        setSelectedThemePath(configuredPath);
        // An item is as wide as the name on it, so a list built afresh is a new width. See the
        // deferred-request rule: ask, do not lay out from here.
        form().invalidateAlign();
    }

    // The themes the list holds now are the manager's own, so the colors the application
    // wears are taken from them rather than from the ones this change took down.
    void ThemePicker::documentsFolderChanged()
    {
        if (isDropdownOpen())
        {
            m_themeFoldersChanged = true;
            return;
        }
        rebuild();
        m_manager.restoreSelectedTheme();
    }

    void ThemePicker::showDropdown(Control& initiator)
    {
        rebuild();
        const std::wstring initialPath = selectedThemePath();
        ComboBox::showDropdown(initiator);
        const std::wstring selectedPath = selectedThemePath();
        // **What the list gives back is the stated theme.** A theme under the pointer is worn and
        // not written, so a list closed on the theme it opened on leaves the config's on.
        if (selectedPath == initialPath)
        {
            m_manager.restoreSelectedTheme();
        }
        else
        {
            m_manager.selectTheme(selectedPath);
        }
        if (m_themeFoldersChanged)
        {
            m_themeFoldersChanged = false;
            rebuild();
        }
    }

    void ThemePicker::previewTheme(const std::wstring_view path)
    {
        if (const AppTheme* theme = m_manager.themeByPath(path))
        {
            m_manager.applyTheme(*theme);
        }
    }

    void ThemePicker::listenToThemeFolders(const bool listen)
    {
        for (const FileThemeSource& source : k_fileThemeSources)
        {
            ThemeFolder* folder = m_manager.fileThemeFolder(source.root);
            if (!folder)
            {
                continue;
            }
            if (listen)
            {
                folder->listeners().insert(this);
            }
            else
            {
                folder->listeners().erase(this);
            }
        }
    }

    const ThemeEntry& ThemePicker::entryOf(const TextItem& item) const
    {
        return m_themes[item.tag().get<std::size_t>()];
    }

    std::optional<std::size_t> ThemePicker::findThemeIndex(const std::wstring_view path) const
    {
        for (std::size_t i = 0; i != m_themes.size(); ++i)
            if (m_themes[i].path == path)
                return i;
        return {};
    }

    void ThemePicker::addTheme(const AppTheme& theme, const std::wstring_view path,
        const std::wstring_view name)
    {
        const Tag entryTag{ m_themes.size() };
        m_themes.push_back(ThemeEntry{
            .iconColors = ThemeIconColors{ theme },
            .path = std::wstring{ path }
        });
        m_themeItems.push_back(TextItem{ entryTag, Text{ std::wstring{ name } } });
    }
}
