module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Documents.Browser;

import ClaFi.Documents.BasePage;
import ClaFi.Documents.Folder;
import ClaFi.Documents.HomePage;
import ClaFi.Documents.List;
import ClaFi.Documents.Page;

import ClaFi.Browser.Control;
import ClaFi.Browser.PageData;
import ClaFi.Browser.Settings;

import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TabbedBox;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Url;

import ClaFi.Controls.Base.Container;
import ClaFi.StdLib;

namespace ClaFi::Documents
{
    using namespace Controls;
    using namespace Browser;

    // The tags a browser tells its two kinds of page apart by.
    export constexpr TagValue k_homePageTag = 1ull;
    export constexpr TagValue k_documentPageTag = 2ull;

    export template<typename T>
        concept IsDocumentsHomePage = std::derived_from<T, DocumentsHomePageBase>;
    export template<typename T>
        concept IsDocumentPage = std::derived_from<T, DocumentPage>;

    export struct DocumentPropertiesTarget
    {
        DocumentsFolder& storage;
        std::filesystem::path file;
        DocumentPage* page{}; // set when the editor opened the window

        void reportConflict(Control& owner) const;
        // Update loaded pages for this file only after storage accepts the new contents.
        [[nodiscard]] bool save(Control& owner, const Dom::DomNodeBase& contents,
            ContainerBase::ControlsAs<BrowserTab> tabs,
            const std::function<void(DocumentPage&)>& update) const;
    };

    // General shows the file properties. Applications can add tabs. See Documents
    export class DocumentPropertiesPanel : public TabbedBox
    {
    public:
        explicit DocumentPropertiesPanel(const CreateParams&);
    public:
        [[nodiscard]] StackPanel& generalPage() { return m_generalPage; }
        [[nodiscard]] virtual bool readProperties(const DocumentPropertiesTarget&, Control& owner);
        [[nodiscard]] virtual bool hasUnsavedEdits() const { return false; }
        [[nodiscard]] virtual bool writeProperties(const DocumentPropertiesTarget&,
            Control& acceptButton);
    protected:
        // Call after an edit so Save reflects hasUnsavedEdits().
        void propertiesChanged();
    private:
        const PageTab<ScrollBox> m_general;
        StackPanel& m_generalPage;
    };

    // A browser over a folder of documents; DocumentsBrowser names its pages. See Documents
    export class DocumentsBrowserBase : public BrowserControl
    {
        friend class DocumentsHomePageBase;
    public:
        using WritableStorages = std::vector<DocumentsFolder*>;
    public:
        template<typename... Args>
        explicit DocumentsBrowserBase(const CreateParams&, Args&&...);
        ~DocumentsBrowserBase() override;
    public:
        [[nodiscard]] static DocumentsHomePageBase* homePageOf(RichControl* page);
        [[nodiscard]] static const DocumentsHomePageBase* homePageOf(const RichControl* page);
        [[nodiscard]] static DocumentPage* documentPageOf(RichControl* page);
        [[nodiscard]] static const DocumentPage* documentPageOf(const RichControl* page);
        [[nodiscard]] DocumentsHomePageBase* currentHomePage() { return homePageOf(currentPage()); }
        [[nodiscard]] DocumentPage* currentDocumentPage() { return documentPageOf(currentPage()); }
        void initialize(BrowserSettings&);
        [[nodiscard]] DocumentsFolder& folder() const { return m_folder; }
        [[nodiscard]] static Dom::Dt::Section storageSettingsSchema();
        [[nodiscard]] DocumentsFolder& storageFolder(const PageData&) const;
        [[nodiscard]] WritableStorages writableStorages() const;
        [[nodiscard]] std::wstring documentPath(const DocumentsFolder&, std::wstring_view relativeName) const;
        [[nodiscard]] DocumentsFolder* writableFolder(const std::filesystem::path&, std::error_code&) const;
        [[nodiscard]] std::optional<Url> resolveAddress(std::wstring_view) const;
        void editStorage(Control& owner, DocumentsFolder* storage);
        void removeStorage(Control& owner, DocumentsFolder& storage);
        void showDocumentProperties(Control& owner, DocumentPropertiesTarget target);
    protected:
        template<typename Page, typename T>
        [[nodiscard]] static Page* taggedPage(T* page, TagValue tag);
        void paintOverlay(PaintEvent&) override;
        void pathChanged(const PageData*) override;
        void nestedKeyDown(KeyDownEvent&) override;
        void nestedAdjustTooltip(AdjustTooltipEvent&) override;
        virtual DocumentPropertiesPanel& createDocumentPropertiesPanel(Panel& parent);
        [[nodiscard]] std::optional<std::wstring> canonicalPagePath(std::wstring_view) const override;
        void initializePageData(PageData&) override;
        void loadChildPages(PageData&) override;
        IconSize pageIconSize(PageData&) override;
        ButtonLayout rootCrumbLayout() const override;
        void drawPageIcon(PageData&, DrawIconEvent&) override;
        bool canLeavePage(BrowserTab&, Control& initiator) override;
        bool canRenamePage(PageData&) override;
        std::wstring renamePage(PageData&, AcceptEditEvent&) override;
        void showPage(BrowserTab&) override;
        // The pages, built on the tab under the tag that tells them apart.
        [[nodiscard]] virtual DocumentsHomePageBase& createHomePage(BrowserTab&) = 0;
        [[nodiscard]] virtual DocumentPage& createDocumentPage(BrowserTab&) = 0;
        [[nodiscard]] static bool isHomePage(const PageData&);
        [[nodiscard]] bool isFolderPage(const PageData&) const;
        [[nodiscard]] DocumentStorageView listingView(const PageData&) const;
        [[nodiscard]] const StorageTiles* storageTilesFor(const PageData&) const;
        // Whether a page is a document: one named with the kind's extension, unless a derived
        // browser knows others.
        [[nodiscard]] virtual bool isDocumentPage(const PageData&) const;
        // The document file a page stands for, or an empty path where there is none to rename.
        [[nodiscard]] virtual std::filesystem::path documentFileOf(const PageData&) const;
    private:
        class FolderTree;
        class FolderWatchPause;
        using Subfolders = std::map<std::filesystem::path, std::unique_ptr<DocumentsFolder>>;
        struct StorageEntry
        {
            std::wstring id;
            std::unique_ptr<DocumentsFolder> folder;
            bool userReadOnly{};
            bool fromDefaults{};
            bool inactiveDefault{};
            mutable Subfolders subfolders{};
            [[nodiscard]] Subfolders relocateSubfolders(const std::filesystem::path& source,
                const std::filesystem::path& target, const std::filesystem::path& root) const;
        };
        using StorageEntries = std::vector<StorageEntry>;
        struct StorageLocation
        {
            const StorageEntry* entry{};
            std::filesystem::path relative{};
        };
    private:
        void setDropTarget(Control*);
        void handleFileDrag(FileDragEvent&);
        [[nodiscard]] bool hasOpenTabAtOrBelow(const std::filesystem::path&) const;
        [[nodiscard]] bool canMoveFrom(const std::filesystem::path&) const;
        [[nodiscard]] std::filesystem::path dropFolder(Control* hit, FileDragEvent&, bool desktop);
        [[nodiscard]] bool canDropMove(const FileDragEvent&, const std::filesystem::path&) const;
        [[nodiscard]] const DocumentsFolder* storageForPath(const std::filesystem::path&) const;
        [[nodiscard]] StorageLocation storageLocation(const DocumentsFolder&) const;
        [[nodiscard]] const StorageEntry* enclosingStorage(const std::filesystem::path&) const;
        [[nodiscard]] static std::wstring dragSourceName(const FilePaths&);
        [[nodiscard]] static std::wstring dropInstruction(const FileDragEvent&, std::wstring_view source);
        [[nodiscard]] Text dropHint(const FileDragEvent&, std::wstring_view source,
            const std::filesystem::path& directory);
        [[nodiscard]] std::wstring dropTargetName(const std::filesystem::path&) const;
        void finishDrop(FileDragEvent&, const std::filesystem::path&);
        void setFileClipboard(FilePaths paths, bool cut, InputStamp);
        void refreshCutItems();
        [[nodiscard]] bool confirmExternalMove(Control& owner, const FilePaths&, const std::filesystem::path&);
        void pasteFiles(Control& owner, const std::filesystem::path& directory, InputStamp);
        [[nodiscard]] PageData* folderPage(const DocumentsFolder&);
        [[nodiscard]] std::filesystem::path chooseDestination(Control& owner,
            DocumentsFolder& from, DocumentTransfer);
        [[nodiscard]] FilePaths transferItems(Control& owner, const FilePaths& sources,
            const std::filesystem::path& directory, DocumentTransfer);
        void followMove(const std::filesystem::path& source, const std::filesystem::path& target,
            DocumentsFolder& destination, PageData& sourcePage, PageData& parent);
        void selectTransferred(DocumentsFolder& destination, const FilePaths& targets);
        void createExplorer(Dom::Section& config);
        void editAddress();
        void refreshFolders();
        [[nodiscard]] DocumentsFolder* folderAt(const StorageEntry&, const std::filesystem::path& relative,
            std::error_code&) const;
        [[nodiscard]] bool canChangeFolder(const DocumentsFolder&, const std::filesystem::path&) const;
        [[nodiscard]] std::wstring renameSubfolder(PageData&, AcceptEditEvent&);
        [[nodiscard]] bool deleteSubfolder(DocumentsFolder&, const std::filesystem::path&,
            std::error_code&, std::wstring& nativeMessage);
        void showFolderProperties(Control&, const DocumentsFolder&, const std::filesystem::path&);
        [[nodiscard]] DocumentListViewMode savedListViewMode(bool storages) const;
        void saveListViewMode(bool storages, DocumentListViewMode);
        [[nodiscard]] static bool isStoragePage(const PageData&);
        [[nodiscard]] const StorageEntry* storageEntry(std::wstring_view id) const;
        [[nodiscard]] const StorageDefault* storageDefault(const std::filesystem::path&) const;
        [[nodiscard]] bool requiresReadOnly(const std::filesystem::path&,
            const DocumentsFolder* editing = nullptr) const;
        [[nodiscard]] std::unique_ptr<DocumentsFolder> makeStorage(
            const std::filesystem::path& path, bool readOnly, std::wstring_view name = {}) const;
        StorageEntry& addStorage(BrowserSettings&, const std::filesystem::path& path,
            bool readOnly, std::wstring_view name);
        void storeStorages(Dom::Section& config) const;
        void updateStorageAccess();
        void collectStorageTiles();
        void refreshStoragePages();
        void storageChanged(std::wstring_view selection);
        [[nodiscard]] std::wstring storagePathError(std::filesystem::path& path,
            const DocumentsFolder* editedStorage) const;
        [[nodiscard]] std::filesystem::path storageToDelete(const DocumentsFolder&, std::error_code&) const;
    private:
        DocumentsFolder& m_folder;
        StorageEntries m_storages{};
        std::unique_ptr<DocumentsFolder> m_missingStorage{};
        StorageTiles m_storageTiles{};
        std::wstring m_storageToSelect{};
        Control* m_dropTarget{};
        ScopedEventConnection m_dropTargetDestroyConnection{};
        ScopedEventConnection m_fileDragConnection{};
        std::wstring m_dragSourceName{};
        Text m_dragHint{};
        FloatPoint m_dragHintPosition{};
        UiTimer m_dropTargetExpandTimer{};
        UiTimer m_storageRefreshTimer{};
        FolderTree* m_folderTree{};
        Control* m_foldersButton{};
        bool m_showFolderTree{ true };
        ScopedEventConnection m_clipboardChangeConnection{};
        FilePaths m_pendingTransferSelection{};
        FilePaths m_cutFiles{};
        std::uint64_t m_cutClipboardGeneration{};
    };

    export [[nodiscard]] DocumentsBrowserBase& documentsBrowserOf(DocumentsBasePage& page);
    export [[nodiscard]] const DocumentsBrowserBase& documentsBrowserOf(const DocumentsBasePage& page);

    template<typename Page, typename T>
    Page* DocumentsBrowserBase::taggedPage(T* page, const TagValue tag)
    {
        return page && page->tag() == tag ? static_cast<Page*>(page) : nullptr;
    }

    export template<IsDocumentsHomePage HomePageType, IsDocumentPage DocumentPageType>
        // The browser with its two page types named. See Documents
        class DocumentsBrowser : public DocumentsBrowserBase
    {
    public:
        using DocumentsBrowserBase::DocumentsBrowserBase;
    public:
        [[nodiscard]] HomePageType* currentHomePage()
        {
            return static_cast<HomePageType*>(DocumentsBrowserBase::currentHomePage());
        }
        [[nodiscard]] DocumentPageType* currentDocumentPage()
        {
            return static_cast<DocumentPageType*>(DocumentsBrowserBase::currentDocumentPage());
        }
    protected:
        DocumentsHomePageBase& createHomePage(BrowserTab&) override;
        DocumentPage& createDocumentPage(BrowserTab&) override;
    };


    //-------------------------------------------------------------------------


    // DocumentsBrowserBase

    template<typename... Args>
    DocumentsBrowserBase::DocumentsBrowserBase(const CreateParams& params, Args&&... args)
        :
        BrowserControl{ params, std::forward<Args>(args)... },
        // The folder the browser shows, which outlives it.
        m_folder{ *REQUIRE_PROPERTY(DocumentsFolder*) }
    {
    }

    // DocumentsBrowser

    template<IsDocumentsHomePage HomePageType, IsDocumentPage DocumentPageType>
    DocumentsHomePageBase& DocumentsBrowser<HomePageType, DocumentPageType>::createHomePage(
        BrowserTab& tab)
    {
        return tab.createPage<HomePageType>(
            Tag{ k_homePageTag },
            &folder(),
            listingView(*tab.pageData()),
            StorageTilesView{ storageTilesFor(*tab.pageData()) }
        );
    }

    template<IsDocumentsHomePage HomePageType, IsDocumentPage DocumentPageType>
    DocumentPage& DocumentsBrowser<HomePageType, DocumentPageType>::createDocumentPage(
        BrowserTab& tab)
    {
        return tab.createPage<DocumentPageType>(
            Tag{ k_documentPageTag },
            &folder(),
            DocumentStorageView{ &storageFolder(*tab.pageData()), isHomePage(*tab.pageData()->parent) }
        );
    }
}
