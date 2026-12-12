module ClaFi.Application.ThemesManager;

import ClaFi.App.ApplicationProperties;

import ClaFi.Application.ThemesManager_Elements;

import ClaFi.Documents.Folder;

import ClaFi.Dom.Formats.ClaFi;

import ClaFi.Core.AppTheme_Baked;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi
{
    namespace
    {
        [[nodiscard]] std::wstring_view missingStyle(const AppTheme& theme, const ElementTable& elements)
        {
            for (const std::wstring_view name : elements.themeRequirements())
            {
                if (!theme.styles.of(name))
                {
                    return name;
                }
            }
            return {};
        }

        void checkDefaultTheme(const NamedTheme& defaultTheme, const ElementTable& elements)
        {
            if (defaultTheme.name.empty())
            {
                noReach("A window application must declare a default theme.");
            }
            const std::wstring_view name = missingStyle(defaultTheme.theme, elements);
            if (name.empty())
            {
                return;
            }
            const ElementRegistration& registration = elements.registrationOf(ElementId{ name });
            std::wstring message = std::format(L"Default theme '{}' lacks style '{}' declared by {}",
                defaultTheme.name, name, registration.owner);
            std::wstring_view separator = L" and required by ";
            for (const std::wstring& group : registration.requiredBy)
            {
                if (group != registration.owner)
                {
                    message.append(separator);
                    message.append(group);
                    separator = L", ";
                }
            }
            message.push_back(L'.');
            noReach(toUtf8(message));
        }
    }

    // UserTheme

    UserTheme::UserTheme(const std::filesystem::path& path)
        :
        m_path{ path }
    {
        Dom::Value<AppTheme> section{ nullptr, AppTheme{} };
        const Dom::FileFormat::ClaFi ff;
        m_readable = ff.loadSectionFromFile(section, path);
        if (m_readable)
        {
            loadTheme(section, m_theme);
        }
    }

    UserTheme::UserTheme(const std::filesystem::path& path, const Documents::DocumentsFolder& folder)
        :
        m_path{ path }
    {
        Dom::Value<AppTheme> section{ nullptr, AppTheme{} };
        m_readable = folder.readDocument(path, section);
        if (m_readable)
        {
            loadTheme(section, m_theme);
        }
    }

    void UserTheme::loadTheme(const Dom::Value<AppTheme>& configNode, AppTheme& theme)
    {
        configNode.getTo(theme);
    }

    ThemeFolder::ThemeFolder(const std::filesystem::path& directory)
        :
        DocumentsFolder{ directory, k_themeKind }
    {
    }

    const UserThemeList& ThemeFolder::userThemes()
    {
        update();
        return m_userThemes;
    }

    const AppTheme* ThemeFolder::themeByName(const std::wstring_view themeName) const
    {
        for (const UserThemePtr& theme : m_userThemes)
            if (theme->readable() && theme->path().filename() == themeName)
                return &theme->theme();

        return nullptr;
    }

    void ThemeFolder::saveTheme(const std::wstring_view themeName,
        Dom::Value<AppTheme>& configNode) const
    {
        const AppTheme* theme = themeByName(themeName);
        if (!theme)
            return;
        saveTheme(*theme, configNode);
    }

    void ThemeFolder::saveTheme(const AppTheme& theme, Dom::Value<AppTheme>& configNode)
    {
        configNode.set(theme);
    }

    bool ThemeFolder::readDocument(const std::filesystem::path& path,
        Dom::DomNodeBase& into) const
    {
        into.set(AppTheme{});
        const Dom::FileFormat::ClaFi ff;
        return ff.loadSectionFromFile(into.as<Dom::Section>(), path);
    }

    bool ThemeFolder::writeDocument(const Dom::DomNodeBase& node,
        const std::filesystem::path& path) const
    {
        std::error_code error;
        return writeDocument(node, path, error);
    }

    bool ThemeFolder::writeDocument(const Dom::DomNodeBase& node,
        const std::filesystem::path& path, std::error_code& error) const
    {
        const Dom::FileFormat::ClaFi ff;
        error.clear();
        try
        {
            ff.saveSectionToFileOrThrow(node.as<Dom::Section>(), path);
            return true;
        }
        catch (const std::system_error& failure)
        {
            error = failure.code();
            return false;
        }
    }

    bool ThemeFolder::isEdited(const std::filesystem::path& path) const
    {
        return !matchesTemplate(path);
    }

    void ThemeFolder::filesRead(const Documents::FilePaths& files)
    {
        m_userThemes.clear();
        m_userThemes.reserve(files.size());
        for (const std::filesystem::path& file : files)
        {
            m_userThemes.push_back(std::make_unique<UserTheme>(file));
        }
    }

    ThemesManager::ThemesManager(AppContext& context, const std::filesystem::path& publisherDirectory,
        const ThemesOffered themesOffered, const NamedTheme& defaultTheme,
        const NamedThemes& additionalThemes,
        const std::filesystem::path& appConfigDirectory,
        const std::filesystem::path& appExecutableDirectory)
        :
        ThemeFolder{ publisherDirectory },
        m_context{ context },
        m_themesOffered{ themesOffered },
        m_defaultTheme{ defaultTheme },
        m_additionalThemes{ additionalThemes },
        m_appConfigThemes{ appConfigDirectory },
        m_appExecutableThemes{ appExecutableDirectory }
    {
        m_appConfigThemes.setReadOnly(true);
        m_appExecutableThemes.setReadOnly(true);
        checkDefaultTheme(m_defaultTheme, m_context.elements());
        std::unordered_set<std::wstring_view> names{
            themePathName(k_defaultThemePath), m_defaultTheme.name
        };
        for (const NamedTheme& theme : m_additionalThemes)
        {
            if (theme.name.empty() || theme.name.find(ThemeRoots::Separator) != std::wstring::npos
                || !names.insert(theme.name).second)
            {
                noReach("An additional theme must have a unique Settings name without a slash.");
            }
        }

        m_themePathConnection = ScopedEventConnection{
            m_context.themePath().connectEvent([this](Dom::ChangeEvent&) {
                restoreSelectedTheme();
            })
        };
        m_colorModeConnection = ScopedEventConnection{
            m_context.colorMode().connectEvent([this](Dom::ChangeEvent&) {
                restoreSelectedTheme();
            })
        };
        m_systemColorModeConnection = ScopedEventConnection{
            Platform::events().connect<SystemColorModeEvent>([this](SystemColorModeEvent&) {
                if (m_context.colorMode().get() == ColorModeSetting::Auto)
                {
                    restoreSelectedTheme();
                }
            })
        };
    }

    std::unique_ptr<Dom::Section> ThemesManager::statedTheme(const Dom::Section& themeNode) const
    {
        const Dom::Value<AppTheme> defaults{ nullptr, m_defaultTheme.theme };
        return Dom::withoutDefaults(themeNode, defaults);
    }

    ThemeFolder* ThemesManager::fileThemeFolder(const std::wstring_view root)
    {
        if (root == ThemeRoots::AppConfig && !m_appConfigThemes.directory().empty())
        {
            return &m_appConfigThemes;
        }
        if (root == ThemeRoots::AppExecutable && !m_appExecutableThemes.directory().empty())
        {
            return &m_appExecutableThemes;
        }
        if (root == ThemeRoots::User && !directory().empty())
        {
            return this;
        }
        return nullptr;
    }

    bool ThemesManager::acceptsTheme(const AppTheme& theme) const
    {
        return m_themesOffered == ThemesOffered::Every
            || missingStyle(theme, m_context.elements()).empty();
    }

    bool ThemesManager::offersTheme(const std::wstring_view root, const UserTheme& theme) const
    {
        return theme.readable() && (root != ThemeRoots::User || acceptsTheme(theme.theme()));
    }

    const AppTheme* ThemesManager::themeByPath(const std::wstring_view path)
    {
        if (path == k_defaultThemePath)
        {
            return &m_defaultTheme.theme;
        }
        const std::wstring_view root = themePathRoot(path);
        const std::wstring_view name = themePathName(path);
        if (root == ThemeRoots::App)
        {
            const auto theme = std::ranges::find(m_additionalThemes, name, &NamedTheme::name);
            return theme == m_additionalThemes.end() ? nullptr : &theme->theme;
        }
        if (ThemeFolder* folder = fileThemeFolder(root))
        {
            for (const UserThemePtr& theme : folder->userThemes())
            {
                if (name == theme->path().stem().wstring() && offersTheme(root, *theme))
                {
                    return &theme->theme();
                }
            }
        }
        return nullptr;
    }

    std::wstring ThemesManager::pathOf(const UserTheme& theme)
    {
        return themePathOf(ThemeRoots::User, theme.path().stem().wstring());
    }

    ColorMode ThemesManager::resolvedColorMode() const
    {
        switch (m_context.colorMode().get())
        {
            case ColorModeSetting::Dark:
                return ColorMode::Dark;
            case ColorModeSetting::Light:
                return ColorMode::Light;
            case ColorModeSetting::Auto:
                break;
        }
        return Platform::systemColorMode();
    }

    void ThemesManager::setColorMode(const ColorModeSetting mode)
    {
        m_context.colorMode().set(mode);
    }

    void ThemesManager::selectTheme(const std::wstring_view path)
    {
        m_context.themePath().set(std::wstring{ path });
    }

    void ThemesManager::restoreSelectedTheme()
    {
        applyTheme(selectedTheme());
    }

    void ThemesManager::applyTheme(const AppTheme& theme)
    {
        applyTheme(theme, resolvedColorMode());
    }

    void ThemesManager::applyTheme(const AppTheme& theme, const ColorMode mode)
    {
        const ElementTable& elements = m_context.elements();
        m_context.takeTheme(theme, bake(theme, mode, elements),
            resolveStyleMetrics(theme, elements));
    }

    const AppTheme& ThemesManager::selectedTheme()
    {
        const std::wstring path = m_context.themePath().get();
        if (const AppTheme* theme = themeByPath(path))
        {
            return *theme;
        }
        return m_defaultTheme.theme;
    }
}
