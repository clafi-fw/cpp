export module ClaFi.Browser.Settings;

import ClaFi.Browser.Consts;

import ClaFi.Dom.Formats.ClaFi;
import ClaFi.Diagnostic.Log;

import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Browser
{
    using namespace Dom::Dt;

    const Section k_viewSchema
    {
        Value{ ConfigNames::CurrentControl, L"" },
        Sequence{ ConfigNames::Viewports, Section{
            Value{ ConfigNames::Path, L"" }, Value{ L"X", 0.0f }, Value{ L"Y", 0.0f },
            Value{ L"Relative", false }, Value{ L"ItemX", 0.0f }, Value{ L"ItemY", 0.0f }
        } }
    };

    // What every entry keeps of a tab; an application adds to it what its own tab shows unopened.
    export const Section k_tabEntrySchema
    {
        Value{ ConfigNames::Id, L"" },
        Value{ ConfigNames::Title, ConfigNames::UntitledPage },
        Value{ ConfigNames::Path, L"" },
        Value{ ConfigNames::Position, 0.0f }, k_viewSchema
    };

    // One visit of a tab's history: the url, and where its page stood in view.
    export const Section k_visitSchema
    {
        Value{ ConfigNames::Url, L"" },
        Value{ ConfigNames::Position, 0.0f }, k_viewSchema
    };

    // What the browser keeps in a tab's own file; the application's tab schema is added to it.
    export const Section k_tabFileSchema
    {
        Sequence{ ConfigNames::BackVisits, k_visitSchema },
        Sequence{ ConfigNames::ForwardVisits, k_visitSchema }
    };

    // The browser's part of the application config - the selected tab and an entry per open tab.
    export template <typename TTabEntrySchema>
    Section createBrowserSettingsSchema(TTabEntrySchema&& tabEntrySchema);

    export using TabEntries = Dom::Sequence<Dom::Section>;
    export using VisitEntries = Dom::Sequence<Dom::Section>;

    // The tab entries in the application config, and a file per shown page. See Browser
    export class BrowserSettings
    {
    public:
        BrowserSettings(Dom::DocumentBase& appConfig, Dom::Dt::Section&& tabSchema);
        [[nodiscard]] Dom::Section& appConfig() const { return m_appConfig; }
        [[nodiscard]] TabEntries& openTabs() const { return m_openTabs; }
        [[nodiscard]] Dom::Value<std::wstring>& selectedTab() const { return m_selectedTab; }
        // The entry of a listed tab.
        [[nodiscard]] Dom::Section& tabEntry(std::wstring_view tabId) const;
        // What a tab keeps, in the tab's own file - read the first time it is asked for.
        [[nodiscard]] Dom::Section& tabConfig(std::wstring_view tabId);
        // Lists a new tab, answering its entry. The tab's file starts empty.
        Dom::Section& addTabEntry(std::wstring_view tabId);
        // Unlists a tab. Its file, where it has one, goes with the next save.
        void deleteTabEntry(std::wstring_view tabId);
        // Lists the tabs in this order. One not named keeps its place after those that are.
        void orderTabEntries(std::span<const std::wstring_view> tabIds);
    private:
        using TabDocument = Dom::Document<Dom::FileFormat::ClaFi>;
        using TabDocuments = std::map<std::wstring, std::unique_ptr<TabDocument>, std::less<>>;
    private:
        // Writes the file of every page that has one and removes every other file from the folder.
        void save();
        [[nodiscard]] std::unique_ptr<TabDocument> createTabDocument(std::wstring_view tabId) const;
        [[nodiscard]] std::filesystem::path tabsFolder() const;
        [[nodiscard]] std::filesystem::path tabFilePath(std::wstring_view tabId) const;
    private:
        Dom::DocumentBase& m_appConfig;
        Dom::Dt::Section m_tabSchema;
        TabEntries& m_openTabs{ (m_appConfig / ConfigNames::OpenTabs).as<TabEntries>() };
        Dom::Value<std::wstring>& m_selectedTab{
            m_appConfig.child(ConfigNames::SelectedTab)->as<Dom::Value<std::wstring>>() };
        TabDocuments m_tabDocuments{};
        ScopedEventConnection m_appConfigSaved{};
    };

    //-------------------------------------------------------------------------


    template <typename TTabEntrySchema>
    Section createBrowserSettingsSchema(TTabEntrySchema&& tabEntrySchema)
    {
        return {
            Value{ ConfigNames::SelectedTab, L"" },
            Sequence
            {
                ConfigNames::OpenTabs,
                Section
                {
                    k_tabEntrySchema,
                    std::forward<TTabEntrySchema>(tabEntrySchema)
                }
            }
        };
    }

    // BrowserSettings

    BrowserSettings::BrowserSettings(Dom::DocumentBase& appConfig, Dom::Dt::Section&& tabSchema)
        :
        m_appConfig{ appConfig },
        m_tabSchema{ k_tabFileSchema, std::move(tabSchema) }
    {
        m_appConfigSaved = m_appConfig.connectEvent([this](Dom::SaveEvent&) {
            save();
        });
    }

    Dom::Section& BrowserSettings::tabEntry(std::wstring_view tabId) const
    {
        Dom::Section* entry = m_openTabs.childWhere(ConfigNames::Id, tabId);
        if (!entry)
            noReach("BrowserSettings: no tab is listed under this id");
        return *entry;
    }

    Dom::Section& BrowserSettings::tabConfig(std::wstring_view tabId)
    {
        const TabDocuments::iterator found = m_tabDocuments.find(tabId);
        if (found != m_tabDocuments.end())
            return *found->second;
        std::unique_ptr<TabDocument> document = createTabDocument(tabId);
        TabDocument& result = *document;
        m_tabDocuments.insert_or_assign(std::wstring{ tabId }, std::move(document));
        const bool read = result.load();
        diagnosticLog(std::format(
            L"tab config {} {}", read ? L"read" : L"absent", result.path().wstring()));
        return result;
    }

    // A file already standing under this id is a closed tab's. It is never read, and the next save
    // writes this document over it.
    Dom::Section& BrowserSettings::addTabEntry(std::wstring_view tabId)
    {
        Dom::Section& entry = m_openTabs.add();
        (entry / ConfigNames::Id).set(tabId);
        m_tabDocuments.insert_or_assign(std::wstring{ tabId }, createTabDocument(tabId));
        diagnosticLog(std::format(L"tab config new {}", tabFilePath(tabId).wstring()));
        return entry;
    }

    void BrowserSettings::deleteTabEntry(std::wstring_view tabId)
    {
        if (Dom::Section* entry = m_openTabs.childWhere(ConfigNames::Id, tabId))
            entry->deleteSelf();
        const TabDocuments::iterator document = m_tabDocuments.find(tabId);
        if (document != m_tabDocuments.end())
            m_tabDocuments.erase(document);
    }

    void BrowserSettings::orderTabEntries(const std::span<const std::wstring_view> tabIds)
    {
        using Entries = std::vector<std::unique_ptr<Dom::DomNodeBase>>;
        Entries& entries = m_openTabs.children();
        std::size_t placed = 0ull;
        for (const std::wstring_view tabId : tabIds)
        {
            const Dom::Section* entry = m_openTabs.childWhere(ConfigNames::Id, tabId);
            const Entries::iterator found = std::ranges::find_if(entries,
                [entry](const std::unique_ptr<Dom::DomNodeBase>& candidate) {
                    return candidate.get() == entry;
                });
            if (!entry || found == entries.end())
                continue;
            std::rotate(entries.begin() + static_cast<std::ptrdiff_t>(placed), found, found + 1);
            ++placed;
        }
    }

    void BrowserSettings::save()
    {
        for (const TabDocuments::value_type& tabDocument : m_tabDocuments)
        {
            tabDocument.second->save();
            diagnosticLog(std::format(
                L"tab config written {}", tabDocument.second->path().wstring()));
        }

        // **The folder is the browser's.** A file in it under an id the entries do not carry is a
        // closed tab's, and this is where it goes: the disk changes when the entries are written,
        // and a run that ends without writing leaves the files the last written entries name.
        std::error_code error{};
        const std::filesystem::directory_iterator files{ tabsFolder(), error };
        for (const std::filesystem::directory_entry& entry : files)
        {
            if (m_openTabs.childWhere(ConfigNames::Id, entry.path().stem().wstring()))
                continue;
            std::filesystem::remove(entry.path(), error);
            diagnosticLog(std::format(L"tab config removed {}", entry.path().wstring()));
        }
    }

    std::unique_ptr<BrowserSettings::TabDocument> BrowserSettings::createTabDocument(
        std::wstring_view tabId) const
    {
        return std::make_unique<TabDocument>(
            tabFilePath(tabId), Dom::AutoSave::No, m_tabSchema, Dom::WriteDefaults::No);
    }

    std::filesystem::path BrowserSettings::tabsFolder() const
    {
        return m_appConfig.path().parent_path() / ConfigNames::OpenTabs;
    }

    // Named by the id, with the extension the application config file has.
    std::filesystem::path BrowserSettings::tabFilePath(std::wstring_view tabId) const
    {
        std::filesystem::path result = tabsFolder() / tabId;
        result += m_appConfig.path().extension();
        return result;
    }
}
