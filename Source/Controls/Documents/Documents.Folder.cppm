export module ClaFi.Documents.Folder;

import ClaFi.Controls.InPlaceEdit;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.DomEngine;
import ClaFi.Core.System.DirWatch;
import ClaFi.Core.System.Events;

import ClaFi.StdLib;

namespace ClaFi::Documents
{
    using namespace Controls;

    // What one kind of document is called and how its files are named. See Documents
    export struct DocumentKind
    {
        std::wstring_view extension;    // what makes a file one of these, dot included
        std::wstring_view noun;         // one of them, as a sentence names it - "script"
        std::wstring_view nounPlural;   // several of them - "scripts"
        std::wstring_view newStem;      // the name a new one is made under - "New Script"
        std::wstring_view attrName;     // the tab config attribute a page keeps its document under
    };

    // A document a new file is made from, offered under its name. See Documents
    export struct DocumentTemplate
    {
        std::wstring name;                          // what New lists it as
        std::wstring newStem;                       // stem of a new file - the kind's when empty
        std::unique_ptr<Dom::DomNodeBase> document; // written into the file - null for an empty one
    };

    export using DocumentTemplates = std::vector<DocumentTemplate>;
    // A worker calls this with the file path. Capture any format settings by value.
    export using DocumentDescriptionReader =
        std::function<std::wstring(const std::filesystem::path&, std::error_code&)>;

    // What to do with the source file after choosing a destination. See Documents
    export enum class DocumentTransfer
    {
        Copy,
        Move
    };

    export using FilePaths = std::vector<std::filesystem::path>;

    // A folder the application offers on the browser's home page. See Documents
    export struct StorageDefault
    {
        std::filesystem::path location;
        std::wstring name{};
        bool readOnly{};
    };

    // A folder of one kind of document, watched while the application is up. See Documents
    export class DocumentsFolder
    {
    public:
        // Told when the folder's files have changed on the disk.
        class IListener
        {
            friend DocumentsFolder;
        public:
            virtual ~IListener() = default;
        protected:
            virtual void documentsFolderChanged() = 0;
        };
    public:
        DocumentsFolder(const std::filesystem::path& directory, const DocumentKind&);
        virtual ~DocumentsFolder() = default;
        DocumentsFolder(const DocumentsFolder&) = delete;
        DocumentsFolder& operator=(const DocumentsFolder&) = delete;
    public:
        [[nodiscard]] std::set<IListener*>& listeners() { return m_listeners; }
        // Empty where the platform names no folder, and then nothing is ever written.
        [[nodiscard]] const std::filesystem::path& directory() const { return m_directory; }
        [[nodiscard]] std::wstring name() const;
        [[nodiscard]] const std::wstring& customName() const { return m_name; }
        void setName(std::wstring_view name);
        [[nodiscard]] const DocumentKind& kind() const { return m_kind; }
        // The application's default folders, in display order. See Documents
        [[nodiscard]] virtual std::span<const StorageDefault> defaultStorages() const { return {}; }
        [[nodiscard]] virtual DocumentDescriptionReader descriptionReader() const { return {}; }
        [[nodiscard]] bool available() const { return m_available; }
        [[nodiscard]] bool readOnly() const { return m_readOnly; }
        void setReadOnly(bool readOnly);
        void detach();
        // What a new file can be made from, in the order New lists them.
        [[nodiscard]] DocumentTemplates& templates() { return m_templates; }
        [[nodiscard]] const DocumentTemplates& templates() const { return m_templates; }
        // The files in the folder, sorted by name - read from the disk on the first ask after the
        // folder has changed.
        [[nodiscard]] const FilePaths& files();
        [[nodiscard]] const FilePaths& subfolders();
        [[nodiscard]] FilePaths filesInTree() const;
        [[nodiscard]] std::filesystem::path subdirectory(const std::filesystem::path& relative,
            std::error_code&) const;
        [[nodiscard]] bool transferFile(const std::filesystem::path&, DocumentsFolder& destination,
            DocumentTransfer, std::error_code&) const;
        [[nodiscard]] bool canChangeFolder(const std::filesystem::path&) const;
        [[nodiscard]] std::wstring createFolder(std::error_code&);
        [[nodiscard]] bool createFolder(std::wstring_view name, std::error_code&);
        [[nodiscard]] std::wstring renameFolder(const std::filesystem::path&, AcceptEditEvent&) const;
        void refresh();
        [[nodiscard]] std::filesystem::path fileOf(std::wstring_view fileName) const;
        [[nodiscard]] std::wstring fileNameOf(std::wstring_view stem) const;
        [[nodiscard]] bool canWrite() const;
        [[nodiscard]] bool canWriteFile(const std::filesystem::path&) const;
        [[nodiscard]] bool canWriteFile(const std::filesystem::path&, std::error_code&) const;
        [[nodiscard]] std::filesystem::path directoryForDeletion() const;
        [[nodiscard]] std::filesystem::path directoryForDeletion(std::error_code&) const;
        [[nodiscard]] bool saveDocument(const Dom::DomNodeBase&, const std::filesystem::path&);
        [[nodiscard]] bool saveDocument(const Dom::DomNodeBase&, const std::filesystem::path&, std::error_code&);
        [[nodiscard]] bool deleteFile(const std::filesystem::path&) const;
        [[nodiscard]] bool deleteFile(const std::filesystem::path&, std::error_code&,
            std::wstring* nativeMessage = nullptr) const;
        // Makes the folder where there is none yet, and answers whether it had to.
        bool needDirectory();
        // Returns false without an error if the directory already exists and is usable.
        bool needDirectory(std::error_code&);
        // Makes a file numbered past the names taken, from the template where one is given.
        [[nodiscard]] std::wstring createFile(const DocumentTemplate* = nullptr);
        [[nodiscard]] std::wstring createFile(const DocumentTemplate*, std::error_code&);
        // Renames a file to the stem an editor was left with, or refuses the name and says why.
        // Answers the new name, and nothing where the file did not move.
        [[nodiscard]] std::wstring renameFile(const std::filesystem::path&, AcceptEditEvent&) const;
        // Refuses a name that is no name at all. Whether the name is free is the caller's.
        virtual void checkNameShape(AcceptEditEvent&, std::wstring_view stem) const;
        // Reads a file's document into the node, whole, and answers whether it could. A file that
        // cannot be read leaves the empty document there.
        [[nodiscard]] virtual bool readDocument(const std::filesystem::path&,
            Dom::DomNodeBase& into) const = 0;
        // Writes the node's document to a file, and answers whether it got there.
        [[nodiscard]] virtual bool writeDocument(const Dom::DomNodeBase&,
            const std::filesystem::path&, std::error_code&) const = 0;
        // Whether a file holds work, which is what is asked about before the file is deleted.
        [[nodiscard]] virtual bool isEdited(const std::filesystem::path&) const = 0;
        // A document's mark, in the inks of where it stands: a crumb, a tab, a tile.
        virtual void drawIcon(std::wstring_view fileName, DrawIconEvent&) = 0;
    protected:
        // Told when the files have been read afresh, for a folder that keeps something per file.
        virtual void filesRead(const FilePaths&) {}
        // Whether the file still holds what one of the templates puts there.
        [[nodiscard]] bool matchesTemplate(const std::filesystem::path&) const;
        void update();
        [[nodiscard]] bool directoryUnchanged(std::error_code&) const;
        void relocate(const std::filesystem::path& directory);
        void stopWatching();
        // Puts the watch over a directory that was made after the watch was set up.
        void watchDirectory();
    private:
        [[nodiscard]] bool prepareWrite(const std::filesystem::path&, std::error_code&);
        [[nodiscard]] bool createChildFolder(std::wstring_view name, std::error_code&);
        [[nodiscard]] std::filesystem::path newFile(std::wstring_view stem, int counter) const;
        void notifyListeners() const;
    private:
        std::filesystem::path m_directory;
        std::filesystem::path m_resolvedDirectory{};
        std::wstring m_name{};
        DocumentKind m_kind;
        DocumentTemplates m_templates{};
        std::optional<DirWatch> m_dirWatcher{};
        ScopedEventConnection m_dirWatchConnection{};
        bool m_available{ true };
        bool m_readOnly{ false };
        bool m_loaded{ false };
        FilePaths m_files{};
        FilePaths m_subfolders{};
        std::set<IListener*> m_listeners{};
    };

    // The folder a browser page shows and whether it is the primary view. See Documents
    export struct DocumentStorageView
    {
        DocumentsFolder* folder;
        bool primary;
    };

    export [[nodiscard]] std::wstring storageName(const std::filesystem::path&);
}
