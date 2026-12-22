module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Documents.BasePage;

import ClaFi.Documents.Folder;

import ClaFi.Browser.Control;

import ClaFi.Controls.Divider;
import ClaFi.Controls.Panel;
import ClaFi.Controls.Stack;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Documents
{
    using namespace Controls;

    // A page of a documents browser: a tool bar, and the browser's questions. See Documents
    export class DocumentsBasePage : public Browser::BrowserPage
    {
    public:
        template<typename... Args>
        explicit DocumentsBasePage(const CreateParams&, Args&&...);
    public:
        // Returns a page of the requested type or null. See Documents#documentsbasepage-pageas
        template<typename Page, typename Source>
        [[nodiscard]] static auto* pageAs(Source* source);
        [[nodiscard]] DocumentsFolder& folder() const { return m_folder; }
        [[nodiscard]] DocumentsFolder& storageFolder() const { return *m_storage.folder; }
        [[nodiscard]] bool primaryStorage() const { return m_storage.primary; }
        void setStorage(DocumentStorageView storage) { m_storage = storage; }
        // Brings the page up on what its tab's view state holds.
        virtual void restoreViewState() {}
        // Whether this page holds work the file behind it has never seen.
        [[nodiscard]] virtual bool hasUnsavedEdits() const { return false; }
        // Whether saveEdits writes without asking anything. A page whose work has no file of its
        // own answers no - it still saves, and asks where first.
        [[nodiscard]] virtual bool canSaveEdits() const { return true; }
        // Puts this page's work on the disk, and answers whether it got there. A question of the
        // page's own stands under the initiator - the crumb, the Up button, the tab being closed.
        [[nodiscard]] virtual bool saveEdits(Control& /*initiator*/) const { return true; }
    protected:
        // Makes this page type available to pageAs. See Documents#documentsbasepage-pageas
        template<typename Page>
        static void identifyPage(Page& page);
        [[nodiscard]] StackPanel& toolBar() const { return m_toolBar; }
        // The panel the tool bar is the body of, for a page adding a bar of its own beside it.
        [[nodiscard]] Panel& topPanel() const { return m_topPanel; }
    private:
        template<typename Page>
        struct GetPageEvent : Event
        {
            Page* page{};
        };
    private:
        DocumentsFolder& m_folder;
        DocumentStorageView m_storage;
        // The tool bar's color, none of its sizes: the divider runs the strip's full width.
        StackPanel& m_topStack{ createTopBar<StackPanel>(
            Orientation::Vertical,
            Elements::ToolBar,
            Radius{ 0.0f },
            Padding{ 0.0f }
        ) };
        Panel& m_topPanel{ m_topStack.add<Panel>(
            Padding{ 4.0f },
            Spacing{ 0.0f, 4.0f }
        ) };
        Divider& m_topDivider{ m_topStack.add<Divider>(
            Padding{ 0.0f, 0.0f }
        ) };
        StackPanel& m_toolBar{ m_topPanel.createBody<StackPanel>(
            Orientation::Horizontal,
            FocusPolicy::Own
        ) };
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    DocumentsBasePage::DocumentsBasePage(const CreateParams& params, Args&&... args)
        :
        BrowserPage{
            params,
            Padding{ 0.0f },
            Spacing{ 0.0f },
            Elements::Page,
            std::forward<Args>(args)...
        },
        // The folder the page's document stands in, which outlives the page.
        m_folder{ *REQUIRE_PROPERTY(DocumentsFolder*) },
        // A page built without a storage prop uses its app folder as the primary view.
        m_storage{ READ_PROPERTY(DocumentStorageView, (DocumentStorageView{ &m_folder, true })) }
    {
        identifyPage(*this);
    }

    template<typename Page, typename Source>
    auto* DocumentsBasePage::pageAs(Source* source)
    {
        GetPageEvent<std::remove_const_t<Page>> event;
        if (source)
            source->emitEvent(event);
        using Target = std::conditional_t<std::is_const_v<Source>, const Page, Page>;
        return static_cast<Target*>(event.page);
    }

    template<typename Page>
    void DocumentsBasePage::identifyPage(Page& page)
    {
        page.connectEvent([&page](GetPageEvent<Page>& event) {
            event.page = &page;
        });
    }
}
