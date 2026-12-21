module ClaFi.Documents.Page;

import ClaFi.Documents.BasePage;
import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;
import ClaFi.Documents.List;
import ClaFi.Documents.Utils;

import ClaFi.Browser.Control;
import ClaFi.Browser.PageData;

import ClaFi.Icons.MessageIcons;

import ClaFi.Controls.Button;
import ClaFi.Controls.ComboBox;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.MessageDialog;
import ClaFi.Controls.Panel;
import ClaFi.Controls.PromptDialog;
import ClaFi.Controls.TextItems;

import ClaFi.StdActions;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Foundation;
import ClaFi.Core.Foundation.EditHistory;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Url;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.StdLib;

namespace ClaFi::Documents
{
    using namespace Controls;

    namespace
    {
        constexpr float k_maxSaveAsFieldWidth = 520.0f;

        void addDestination(TextItems& destinations, const AppContext& context, const DocumentsFolder& folder)
        {
            const Text path = context.fileLink(folder.directory());
            TooltipText hint;
            hint << path;
            destinations.emplace_back(
                Text{ folder.name(), k_endLine, ColoredText{ InkGrade::Muted, path } },
                std::move(hint)
            );
        }

        class SaveAsDialog final : public PromptDialog
        {
        public:
            SaveAsDialog(Control& owner, std::wstring_view title, std::wstring_view name,
                TextItems& destinations, std::optional<std::size_t> initialDestinationIndex,
                const DocumentsBrowserBase& browser,
                DocumentsBrowserBase::WritableStorages& folders);
        public:
            [[nodiscard]] std::optional<std::size_t> selectedDestinationIndex() const
                { return m_destination.selectedItemIndex(); }
        private:
            Panel& m_fields;
            Panel& m_row;
            ComboBox& m_destination;
        };

        SaveAsDialog::SaveAsDialog(Control& owner, const std::wstring_view title,
            const std::wstring_view name, TextItems& destinations,
            const std::optional<std::size_t> initialDestinationIndex,
            const DocumentsBrowserBase& browser, DocumentsBrowserBase::WritableStorages& folders)
            :
            PromptDialog{ owner, title, name },
            m_fields{ messagePanel().createTopBar<Panel>(Spacing{ 4.0f }) },
            m_row{ m_fields.createBody<Panel>(Spacing{ 8.0f }) },
            m_destination{ m_row.createBody<ComboBox>(
                destinations,
                Elements::Button,
                ButtonLayout::IconLeft,
                DropdownItemLayout{ ButtonLayout::IconLeft },
                IconSize{ 24.0f },
                DropdownItemIconSize{ 24.0f },
                SelectedItemIndex{ initialDestinationIndex },
                PlaceholderText{ ColoredText{ InkGrade::Muted, L"Choose a storage" } },
                MinSize{ 300.0f, 0.0f },
                MaxSize{ k_maxSaveAsFieldWidth, k_maxFloat },
                DropdownMaxSize{ 680.0f, 240.0f }
            ) }
        {
            promptBox().setMaxSize({ k_maxSaveAsFieldWidth, k_maxFloat });
            m_fields.createTopBar<Label>(L"Save in");
            m_fields.createBottomBar<Label>(L"Name");
            Button& browse = m_row.createRightBar<Button>(L"Browse...", VerticalAlign::Center);
            browse.onClick([this, &folders, &browser, &destinations, &browse](ClickEvent&) {
                const std::filesystem::path start =
                    folders[selectedDestinationIndex().value_or(0)]->directory();
                const auto path = browseFolder(L"Save in folder", start);
                if (!path)
                {
                    return;
                }
                std::error_code error;
                DocumentsFolder* folder = browser.writableFolder(*path, error);
                if (!folder)
                {
                    ContextMessage::show(browse, Icons::fileErrorText(
                        L"Choose a folder in a writable storage. Cannot save in ",
                        appContext().fileLink(*path), error, MessageIcon::None));
                    return;
                }
                const auto found = std::ranges::find(folders, folder);
                const std::size_t index = found - folders.begin();
                if (found == folders.end())
                {
                    folders.push_back(folder);
                    addDestination(destinations, appContext(), *folder);
                }
                m_destination.setSelectedItemIndex(index);
                m_destination.invalidateFormAlign();
            });
            m_destination.onDrawItemIcon([](DrawItemIconEvent& event) {
                drawStorageIcon(event);
            });
            acceptButton().bindEnabled([this]() {
                return selectedDestinationIndex().has_value();
            }, StatePropagation::Stop);
            m_destination.onSelectionChange([this](ComboBox::SelectionChangeEvent&) {
                acceptButton().invalidateState();
            });
            if (!initialDestinationIndex)
            {
                m_destination.makeCurrentItem();
            }
        }
    }

    bool DocumentPage::hasUnsavedEdits() const
    {
        if (m_savedUnderAnotherName)
            return false;
        // **The saved document is the other side of the comparison**, not a flag kept as edits
        // arrive. A saved side that cannot be read is work the disk does not hold.
        // See Documents#documentpage-hasunsavededits
        const std::unique_ptr<Dom::DomNodeBase> saved = documentNode().clone(nullptr);
        if (!readSavedDocument(*saved))
            return true;
        return !Dom::sameValue(documentNode(), *saved);
    }

    bool DocumentPage::saveEdits(Control& initiator) const
    {
        const SaveResult result = saveToCurrentFile(initiator);
        if (result == SaveResult::NeedsName)
            return !saveAsFile(initiator).empty();
        return result == SaveResult::Saved;
    }

    DocumentPage::SaveResult DocumentPage::saveToCurrentFile(Control& initiator) const
    {
        std::error_code error;
        if (canWriteBack(error))
        {
            if (writeDocument(error))
                return SaveResult::Saved;
        }
        else if (!error)
            return SaveResult::NeedsName;

        ContextMessage::show(initiator, notSavedText(appContext(), documentFile(), error));
        return SaveResult::Failed;
    }

    Dom::DomNodeBase& DocumentPage::documentNode() const
    {
        return tabConfig() / folder().kind().tabContentKey;
    }

    std::filesystem::path DocumentPage::documentFile() const
    {
        return storageFolder().fileOf(pageData().name);
    }

    bool DocumentPage::loadDocument() const
    {
        return readSavedDocument(documentNode());
    }

    bool DocumentPage::readSavedDocument(Dom::DomNodeBase& into) const
    {
        return storageFolder().readDocument(documentFile(), into);
    }

    void DocumentPage::setEditHistory(IEditHistory& history)
    {
        m_editHistory = &history;
        StdActions::invalidateHistory();
    }

    void DocumentPage::showProperties()
    {
        DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        browser.showDocumentProperties(m_propertiesButton, {
            .storage = storageFolder(),
            .file = documentFile(),
            .page = this
        });
    }

    bool DocumentPage::canWriteBack(std::error_code& error) const
    {
        return canSaveEdits() && storageFolder().canWriteFile(documentFile(), error);
    }

    bool DocumentPage::canSaveAs() const
    {
        const DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        return !browser.writableStorages().empty();
    }

    bool DocumentPage::writeDocument(std::error_code& error) const
    {
        return canSaveEdits() && storageFolder().saveDocument(documentNode(), documentFile(), error);
    }

    Text notSavedText(const AppContext& context, const std::filesystem::path& path,
        const std::error_code& error)
    {
        return Icons::fileErrorText(L"Could not save ", context.fileLink(path), error);
    }

    void DocumentPage::saveAs(Control& initiator)
    {
        const std::wstring path = saveAsFile(initiator);
        if (path.empty())
            return;
        // The name the page already has: the file was written over, which is Save, and the tab
        // stands where it stands.
        if (path == pageData().path())
            return;

        // Said before the tab moves, and read by the question canLeavePage puts. The work is on
        // the disk under the name that was just given, so there is nothing left to ask about.
        m_savedUnderAnotherName = true;

        // **Only the going waits**: taking the tab to what it wrote rebuilds this page, and the
        // frames above the press go on reading the button that goes down with it. The browser holds
        // that wait, because it outlives what the going destroys.
        tab().browserControl().goToLater(Url{ path, tab().anchor() });
    }

    std::wstring DocumentPage::saveAsFile(Control& initiator) const
    {
        const DocumentsBrowserBase& browser = documentsBrowserOf(*this);
        DocumentsBrowserBase::WritableStorages storages = browser.writableStorages();
        if (storageFolder().canWrite() && std::ranges::find(storages, &storageFolder()) == storages.end())
        {
            storages.insert(storages.begin(), &storageFolder());
        }
        if (storages.empty())
        {
            ContextMessage::show(initiator, Text{ L"Add or enable a writable storage to save a copy." });
            return {};
        }
        const DocumentKind& kind = folder().kind();
        // The prompt opens on the name this page already stands under - the name the user is
        // working from, and the one they are about to vary.
        const std::wstring currentStem = std::filesystem::path{ pageData().name }.stem().wstring();
        const std::wstring title = std::wstring{ L"Save " }.append(kind.singularName)
            .append(L" as");
        TextItems destinations{};
        std::optional<std::size_t> initialDestinationIndex{};
        for (DocumentsFolder* storage : storages)
        {
            if (storage == &storageFolder() || storages.size() == 1)
            {
                initialDestinationIndex = destinations.size();
            }
            addDestination(destinations, appContext(), *storage);
        }
        DocumentsFolder* storage{};
        SaveAsDialog dialog{
            initiator,
            title,
            currentStem,
            destinations,
            initialDestinationIndex,
            browser,
            storages
        };
        dialog.onAccept([this, &dialog, &storages, &storage](AcceptEditEvent& event) {
            const auto destination = dialog.selectedDestinationIndex();
            if (!destination)
            {
                event.refuse(L"Choose a storage for the copy.");
                return;
            }
            const std::wstring stem{ event.text.plainText() };
            DocumentsFolder& selected = *storages[*destination];
            selected.validateFileStem(event, stem);
            if (event.refused())
                return;

            const std::filesystem::path path = selected.fileOf(selected.fileNameOf(stem));
            std::error_code errorCode;
            if (!selected.canWriteFile(path, errorCode))
            {
                event.refuse(errorCode ? operationError(L"Could not check the file.", errorCode)
                    : L"This file cannot be written.");
                return;
            }

            // **A name already taken is a question, not a refusal.** Writing over a document is a
            // thing the user may well have meant, and the one who typed the name is the only one
            // who can say whether they did.
            const bool exists = std::filesystem::exists(path, errorCode);
            if (errorCode)
            {
                event.refuse(operationError(L"Could not check the destination.", errorCode));
                return;
            }
            if (exists && !confirmReplacing(event.askedBy, path))
            {
                event.refuse();
                return;
            }
            storage = &selected;
        });
        if (!dialog.execute())
            return {};

        const std::wstring fileName = storage->fileNameOf(dialog.text());
        const std::filesystem::path path = storage->fileOf(fileName);
        std::error_code error;
        if (!storage->saveDocument(documentNode(), path, error))
        {
            ContextMessage::show(initiator, notSavedText(appContext(), path, error));
            return {};
        }
        return browser.documentPath(*storage, fileName);
    }

    bool DocumentPage::confirmReplacing(Control& initiator, const std::filesystem::path& file) const
    {
        // Owned by the answer that asked for the name to be taken, so it stands on top of the
        // naming question with the name the user typed still on screen behind it.
        Text message{};
        message << appContext().fileLink(file, file.filename().wstring()) << L" already exists. Replace it?";

        // A warning, not a question: the triangle is what says the answer cannot be taken back,
        // and what stands under this name now is about to stop existing.
        MessageDialog dialog{
            initiator,
            std::wstring{ L"Replace " }.append(folder().kind().singularName),
            message,
            MessageIcon::Warning
        };
        // Dismissed without an answer is no, which is what makes Escape the safe way out.
        return dialog.executeYesNo() == DialogAnswer::Yes;
    }
}
