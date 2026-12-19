module;
#include "../System/EventBindings.h"
export module ClaFi.Core.DomEngine_Document;

import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Dt;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::Dom
{
    export class FileFormatBase
    {
    public:
        virtual ~FileFormatBase() = default;
        virtual void writeHeader(std::wostream&) const {}
        virtual void readHeader(std::wistream&) const {}
        virtual void loadSectionFromStream(Section&, std::wistream&) const = 0;
        virtual void saveSectionToStream(const Section&, std::wostream&) const = 0;
        // Answers whether the file was written whole.
        bool saveSectionToFile(const Section&, const std::filesystem::path&) const;
        // Throws on failure with the operation and its error code.
        void saveSectionToFileOrThrow(const Section&, const std::filesystem::path&) const;
        bool loadSectionFromFile(Section&, const std::filesystem::path&, std::error_code&) const;
        // Answers whether there was a file to read.
        bool loadSectionFromFile(Section&, const std::filesystem::path&) const;
    protected:
        [[nodiscard]] static std::wstring readStream(std::wistream& stream);
        static bool match(std::wstring_view& text, wchar_t character);
    };

    export template <typename Format>
        concept IsFormatType = requires()
    {
        std::is_base_of<FileFormatBase, Format>();
    };


    // Whether the document writes itself back as it changes.
    export enum class AutoSave
    {
        Yes,
        No
    };

    // Whether a saved document repeats what its layout already says. See Dom
    export enum class WriteDefaults
    {
        Yes,
        No
    };

    export class DocumentBase;

    // The document has been written to its file; what keeps files beside it writes them here.
    export class SaveEvent : public EventOf<DocumentBase>
    {
    public:
        explicit SaveEvent(DocumentBase& sender);
    };

    export class DocumentBase : public Section
    {
    public:
        explicit DocumentBase(const std::filesystem::path& path, AutoSave autosave = AutoSave::No,
            const Dt::Section& layout = {}, WriteDefaults = WriteDefaults::Yes);
    public:
        DECLARE_EVENT(SaveEvent, OnSave, onSave)
    public:
        [[nodiscard]] const std::filesystem::path& path() const { return m_path; }
        // Reads the file, answering whether there was one.
        virtual bool load() = 0;
        virtual void save() = 0;
        virtual void saveOrThrow() { save(); }
    protected:
        virtual void autoSave() = 0;
        // What the layout alone builds. Null unless the document states only what it changes.
        [[nodiscard]] const Section* defaults() const;
    private:
        void bindAutoSave();
    private:
        const std::filesystem::path m_path;
        AutoSave m_autoSave;
        // A node's default is the value it was built with, and the first set overwrites it, so
        // this is taken while the tree still holds what the layout put there.
        std::unique_ptr<DomNodeBase> m_defaults;
    };

    export template <IsFormatType Format>
        class Document : public DocumentBase
    {
    public:
        using DocumentBase::DocumentBase;
        [[nodiscard]] Format& format();
        bool load() override;
        void save() override;
        void saveOrThrow() override;
    protected:
        void autoSave() override;
    private:
        Format m_format{};
        bool m_loading{};
    };
}

// =========================================================================
// **Implementations**
// =========================================================================

namespace ClaFi::Dom
{
    // --- DocumentBase ---

    // --- SaveEvent ---

    SaveEvent::SaveEvent(DocumentBase& sender)
        :
        EventOf<DocumentBase>{ sender }
    {
    }

    DocumentBase::DocumentBase(const std::filesystem::path& path, AutoSave autosave,
        const Dt::Section& layout, WriteDefaults writeDefaults)
        :
        Section{ nullptr },
        m_path{ path },
        m_autoSave{ autosave }
    {
        layout.apply(*this);
        // Here, before anything has been loaded or set, the tree holds the layout and nothing
        // else. DomSection::clone builds fresh nodes, so the copy carries no handlers and stays
        // inert for the document's lifetime.
        if (writeDefaults == WriteDefaults::No)
        {
            m_defaults = clone(nullptr);
        }
        bindAutoSave();
    }

    const Section* DocumentBase::defaults() const
    {
        // DomSection::clone returns a DomSection whatever it was called on.
        return static_cast<const Section*>(m_defaults.get());
    }

    void DocumentBase::bindAutoSave()
    {
        if (m_autoSave == AutoSave::No)
        {
            return;
        }

        onNestedChange([this](NestedChangeEvent&)
            {
                autoSave();
            });
    }

    // --- Document<Format> ---

    template <IsFormatType Format>
    Format& Document<Format>::format()
    {
        return m_format;
    }

    template <IsFormatType Format>
    bool Document<Format>::load()
    {
        ScopedPushPop _{ m_loading, true };
        return m_format.loadSectionFromFile(*this, path());
    }

    template <IsFormatType Format>
    void Document<Format>::save()
    {
        try
        {
            saveOrThrow();
        }
        catch (const std::ios_base::failure&)
        {
        }
    }

    template <IsFormatType Format>
    void Document<Format>::saveOrThrow()
    {
        const Section* layoutDefaults = defaults();
        if (layoutDefaults)
        {
            m_format.saveSectionToFileOrThrow(*withoutDefaults(*this, *layoutDefaults), path());
        }
        else
        {
            m_format.saveSectionToFileOrThrow(*this, path());
        }
        emitEvent<SaveEvent>(*this);
    }

    template <IsFormatType Format>
    void Document<Format>::autoSave()
    {
        if (!m_loading)
        {
            save();
        }
    }
}
