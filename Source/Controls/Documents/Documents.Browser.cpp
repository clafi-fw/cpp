module ClaFi.Documents.Browser;

import ClaFi.Documents.BasePage;
import ClaFi.Documents.Folder;
import ClaFi.Documents.HomePage;
import ClaFi.Documents.List;
import ClaFi.Documents.Page;
import ClaFi.Documents.Utils;

import ClaFi.App.Settings;

import ClaFi.Browser.BreadCrumbBar;
import ClaFi.Browser.Consts;
import ClaFi.Browser.Control;
import ClaFi.Browser.PageData;
import ClaFi.Browser.Settings;

import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Base.ExpanderBase;
import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.DialogTitle;
import ClaFi.Controls.Expander;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.Menu;
import ClaFi.Controls.MessageDialog;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.Panel;
import ClaFi.Controls.PromptDialog;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.TabStrip;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.Tree;

import ClaFi.Icons.CopyIcon;
import ClaFi.Icons.ErrorIcon;
import ClaFi.Icons.HomeIcon;
import ClaFi.Icons.MessageIcons;
import ClaFi.Icons.PasteIcon;
import ClaFi.Icons.RefreshIcon;
import ClaFi.Icons.RenameIcon;
import ClaFi.Icons.RowIcons;

import ClaFi.StdActions;

import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Foundation;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.Transfer.Clipboard;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Source;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.FileTransfer;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.Scaler;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.Url;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Documents
{
    using namespace Controls;
    using namespace Browser;

    // Small enough to sit inside a tab's caption line or a crumb's.
    constexpr IconSize k_pageIconSize{ 16.0f };

    namespace
    {
        constexpr std::wstring_view k_storagePrefix = L"Storage";
        constexpr std::wstring_view k_primaryStorageId = L"Storage1";
        constexpr std::wstring_view k_storages = L"DocumentStorages";
        constexpr std::wstring_view k_primaryRemoved = L"PrimaryStorageRemoved";
        constexpr std::wstring_view k_primaryReadOnly = L"PrimaryStorageReadOnly";
        constexpr std::wstring_view k_storageListMode = L"StorageListViewMode";
        constexpr std::wstring_view k_sidebarWidth = L"FolderTreeWidth";
        constexpr std::wstring_view k_sidebarVisible = L"FolderTreeVisible";
        constexpr float k_defaultWidth = 196.0f;
        constexpr std::wstring_view k_fileListMode = L"FileListViewMode";
        constexpr std::wstring_view k_primaryName = L"PrimaryStorageName";
        constexpr std::wstring_view k_name = L"Name";
        constexpr std::wstring_view k_location = L"Location";
        constexpr std::wstring_view k_readOnly = L"ReadOnly";
        constexpr std::wstring_view k_fromDefaults = L"FromDefaults";
        constexpr std::wstring_view k_removed = L"Removed";
        using StorageSettings = Dom::Sequence<Dom::Section>;
        using StoragePathValidator = std::function<std::wstring(std::filesystem::path&)>;
        using ReadOnlyLocation = std::function<bool(const std::filesystem::path&)>;
        using PropertiesForm = Form<PanelBase>;

        void addFileProperty(StackPanel& page, const std::wstring_view caption, Text value)
        {
            constexpr float k_captionWidth = 72.0f;
            Panel& row = page.add<Panel>(Spacing{ 8.0f }, VerticalAlign::Top);
            row.createLeftBar<Label>(
                Text{ caption },
                TextFormat{ InkGrade::Muted },
                MinSize{ k_captionWidth, 0.0f },
                MaxSize{ k_captionWidth, k_maxFloat },
                VerticalAlign::Top
            );
            row.createBody<LabelWithTextLayout>(
                value.firstLink() ? ClickTarget::Self : ClickTarget::Parent,
                std::move(value),
                WordWrap::Yes
            );
        }

        void addFileProperties(StackPanel& page, const DocumentPropertiesTarget& target,
            const std::wstring_view fileName, const std::wstring_view storageName)
        {
            const std::filesystem::path& file = target.file;
            const AppContext& context = page.appContext();
            addFileProperty(page, L"File", context.fileLink(file, fileName));
            if (!file.empty())
            {
                addFileProperty(page, L"Folder", context.fileLink(file.parent_path()));
            }
            Text storage{ storageName };
            if (!target.storage.available())
            {
                storage << L" (disconnected)";
            }
            else if (target.storage.readOnly())
            {
                storage << L" (read-only)";
            }
            addFileProperty(page, L"Storage", std::move(storage));
            if (file.empty())
            {
                return;
            }

            std::error_code error;
            const std::uintmax_t bytes = std::filesystem::file_size(file, error);
            if (error)
            {
                addFileProperty(page, L"Status",
                    Text{ Icons::messageText(MessageIcon::Error, L"Could not read file properties. "),
                        errorDescription(error) });
                return;
            }
            addFileProperty(page, L"Size",
                Text{ std::to_wstring(bytes), bytes == 1 ? L" byte" : L" bytes" });
            const std::filesystem::file_time_type modified =
                std::filesystem::last_write_time(file, error);
            if (error)
            {
                addFileProperty(page, L"Modified",
                    Text{ Icons::messageText(MessageIcon::Error, L"Could not read the modification time. "),
                        errorDescription(error) });
                return;
            }
            addFileProperty(page, L"Modified", Text{
                std::format(L"{:%F %T} UTC", std::chrono::floor<std::chrono::seconds>(modified))
            });
        }

        PromptBox& addStorageField(Panel& panel, const std::wstring_view value)
        {
            return panel.createBody<PromptBox>(
                Elements::Section,
                Border{ Thickness::Thin },
                Padding{ 6.0f, 4.0f },
                MinSize{ 340.0f, 0.0f },
                WordWrap::No,
                Text{ value }
            );
        }

        class PropertiesDialog : public PropertiesForm
        {
        public:
            using PropertiesForm::setUserResizable;
        public:
            PropertiesDialog(Control& owner, std::wstring_view title, const wchar_t* action,
                bool closeOnly = false);
        public:
            [[nodiscard]] Panel& fields() { return m_fields; }
            [[nodiscard]] Button& acceptButton() { return m_acceptButton; }
            [[nodiscard]] StackPanel& answers() { return m_answers; }
        private:
            Panel& m_fields;
            StackPanel& m_answers;
            Button& m_acceptButton;
        };

        struct PropertiesChangedEvent : public EventOf<DocumentPropertiesPanel>
        {
            using EventOf<DocumentPropertiesPanel>::EventOf;
        };

        class DocumentPropertiesDialog final : public PropertiesDialog
        {
        public:
            DocumentPropertiesDialog(Control& owner, std::wstring_view title, bool closeOnly);
        public:
            void saveOnAccept(DocumentPropertiesPanel& panel, const DocumentPropertiesTarget&);
        protected:
            [[nodiscard]] bool dismissOnOutsideClick() const override;
        private:
            const DocumentPropertiesPanel* m_filePanel{};
        };

        class StoragePropertiesDialog final : public PropertiesDialog
        {
        public:
            StoragePropertiesDialog(Control& owner, std::wstring_view title,
                const std::filesystem::path& location, std::wstring_view name,
                const std::filesystem::path& startFolder,
                bool readOnly, StoragePathValidator validate, ReadOnlyLocation);
        public:
            [[nodiscard]] const std::filesystem::path& location() const { return m_acceptedLocation; }
            [[nodiscard]] const std::wstring& customName() const { return m_acceptedName; }
            [[nodiscard]] bool userReadOnly() const { return m_userReadOnly; }
            [[nodiscard]] bool readyToClose() override;
        protected:
            void nestedKeyDown(KeyDownEvent&) override;
        private:
            [[nodiscard]] bool hasLocation() const;
            void locationChanged();
            void browse();
            void accept();
        private:
            StoragePathValidator m_validate;
            ReadOnlyLocation m_readOnlyLocation;
            std::filesystem::path m_startFolder;
            std::filesystem::path m_acceptedLocation{};
            std::wstring m_acceptedName{};
            bool m_useFolderName;
            Panel& m_nameField;
            PromptBox& m_name;
            Panel& m_locationField;
            Panel& m_locationRow;
            PromptBox& m_location;
            CheckBox& m_readOnly;
            bool m_userReadOnly;
            bool m_requiresReadOnly{};
            bool m_browsing{ false };
        };

        enum class StorageRemoval
        {
            Cancel,
            Disconnect,
            DeleteFolder
        };

        class StorageRemovalDialog final : public MessageBoxBase
        {
        public:
            StorageRemovalDialog(Control& owner, const DocumentsFolder& storage, bool canDelete);
        public:
            [[nodiscard]] StorageRemoval execute();
        private:
            static void drawDeleteFolder(DrawIconEvent&);
            void select(bool deleteFolder);
        private:
            bool m_deleteFolder{ false };
            StorageRemoval m_answer{ StorageRemoval::Cancel };
            RadioButton* m_disconnect{};
            RadioButton* m_delete{};
        };

        PropertiesDialog::PropertiesDialog(Control& owner, const std::wstring_view title,
            const wchar_t* action, const bool closeOnly)
            :
            PropertiesForm{
                owner.appContext(),
                WindowRole::Menu,
                &owner,
                Elements::Menu,
                ClickTarget::Self,
                MouseFocus::Keep,
                Padding{ 0.0f },
                Spacing{ 0.0f }
            },
            m_fields{ createBody<Panel>(Elements::Page, Padding{ 12.0f }, Spacing{ 8.0f }) },
            m_answers{ createBottomBar<StackPanel>(
                Orientation::Horizontal,
                ItemSizing::Equal,
                Spacing{ 8.0f },
                Padding{ 12.0f, 8.0f }
            ) },
            m_acceptButton{ m_answers.add<Button>(
                closeOnly ? L"Close" : action,
                HorizontalTextAnchor::Center
            ) }
        {
            setAutoFit(AutoFit::Yes);
            setDropdownClearance(1.0f);
            setPlacement(FormPlacement::BottomLeft, owner.boundsInForm());
            setWindowTitle(title);
            createTopBar<DialogTitle>(
                TitleButtons::Close,
                Text{ title },
                MaxSize{ 480.0f, k_maxFloat },
                Padding{ 8.0f, 0.0f }
            );
            Button& dismiss = closeOnly ? m_acceptButton
                : m_answers.add<Button>(L"Cancel", HorizontalTextAnchor::Center);
            dismiss.onClick([](ClickEvent& event) {
                event.closeForm();
            });
            m_acceptButton.makeCurrentItem();
        }

        DocumentPropertiesDialog::DocumentPropertiesDialog(Control& owner,
            const std::wstring_view title, const bool closeOnly)
            :
            PropertiesDialog{ owner, title, L"Save", closeOnly }
        {
            setPreferredSize({ 524.0f, 380.0f });
            setMinSize({ 400.0f, 220.0f });
            setUserResizable(true);
            fields().setPadding(0.0f);
            fields().setRadius(0.0f);
        }

        void DocumentPropertiesDialog::saveOnAccept(DocumentPropertiesPanel& panel,
            const DocumentPropertiesTarget& target)
        {
            m_filePanel = &panel;
            acceptButton().onGetState([&panel](GetStateEvent& event) {
                event.state.enabled = panel.hasUnsavedEdits();
                event.stopPropagation();
            });
            panel.connectEvent([this](PropertiesChangedEvent&) {
                acceptButton().invalidateState();
            });
            acceptButton().onClick([&target, &panel](ClickEvent& event) {
                Control& button = *event.control;
                std::error_code error;
                if (!target.storage.canWriteFile(target.file, error))
                {
                    const Text file = button.appContext().fileLink(target.file);
                    Text message = Icons::messageText(MessageIcon::Error, L"Could not save properties for ");
                    message << file << L".";
                    if (error)
                    {
                        message << L" " << errorDescription(error);
                    }
                    ContextMessage::show(button, std::move(message));
                    return;
                }
                if (panel.writeProperties(target, button))
                {
                    event.closeForm();
                }
            });
        }

        bool DocumentPropertiesDialog::dismissOnOutsideClick() const
        {
            return !m_filePanel || !m_filePanel->hasUnsavedEdits();
        }

        StoragePropertiesDialog::StoragePropertiesDialog(Control& owner,
            const std::wstring_view title, const std::filesystem::path& location,
            const std::wstring_view name,
            const std::filesystem::path& startFolder, const bool readOnly,
            StoragePathValidator validate, ReadOnlyLocation readOnlyLocation)
            :
            PropertiesDialog{ owner, title, L"OK" },
            m_validate{ std::move(validate) },
            m_readOnlyLocation{ std::move(readOnlyLocation) },
            m_startFolder{ startFolder },
            m_useFolderName{ name.empty() },
            m_nameField{ fields().createTopBar<Panel>(Spacing{ 4.0f }) },
            m_name{ addStorageField(m_nameField, name.empty() ? storageName(location) : name) },
            m_locationField{ fields().createBody<Panel>(Spacing{ 4.0f }) },
            m_locationRow{ m_locationField.createBody<Panel>(Spacing{ 8.0f }) },
            m_location{ addStorageField(m_locationRow, location.wstring()) },
            m_readOnly{ fields().createBottomBar<CheckBox>(L"Read-only") },
            m_userReadOnly{ readOnly },
            m_requiresReadOnly{ m_readOnlyLocation(location) }
        {
            m_nameField.createTopBar<Label>(L"Name");
            m_locationField.createTopBar<Label>(L"Location");
            m_locationRow.createRightBar<Button>(
                L"Browse...",
                OnClick{ [this](ClickEvent&) {
                    browse();
                } }
            );

            acceptButton().onGetState([this](GetStateEvent& event) {
                event.state.enabled = hasLocation();
                event.stopPropagation();
            });
            acceptButton().onClick([this](ClickEvent&) {
                accept();
            });
            m_name.onTextEdit([this](TextEditEvent&) {
                m_useFolderName = m_name.text().plainText().find_first_not_of(L" \t\r\n")
                    == std::wstring_view::npos;
            });
            m_location.onTextEdit([this](TextEditEvent&) {
                locationChanged();
            });
            m_readOnly.onGetState([this](GetStateEvent& event) {
                event.state.selected = m_userReadOnly || m_requiresReadOnly;
                event.state.enabled = !m_requiresReadOnly;
                event.stopPropagation();
            });
            m_readOnly.onClick([this](ClickEvent&) {
                m_userReadOnly = !m_userReadOnly;
                m_readOnly.invalidateState();
            });
            PromptBox& first = location.empty() ? m_location : m_name;
            first.makeCurrentItem();
            first.selectAll();
        }

        bool StoragePropertiesDialog::readyToClose()
        {
            return !m_browsing && PropertiesDialog::readyToClose();
        }

        void StoragePropertiesDialog::nestedKeyDown(KeyDownEvent& event)
        {
            if (event.key == Keys::Return && !event.modifiers.shift
                && (m_name.isFocused() || m_location.isFocused()))
            {
                event.handled = true;
                accept();
                return;
            }
            PropertiesDialog::nestedKeyDown(event);
        }

        bool StoragePropertiesDialog::hasLocation() const
        {
            return m_location.text().plainText().find_first_not_of(L" \t\r\n") != std::wstring_view::npos;
        }

        void StoragePropertiesDialog::locationChanged()
        {
            const std::filesystem::path location{ m_location.text().plainText() };
            m_requiresReadOnly = m_readOnlyLocation(location);
            m_readOnly.invalidateState();
            if (m_useFolderName)
            {
                m_name.text() = Text{ storageName(location) };
                m_name.invalidateFormAlign();
            }
            acceptButton().invalidateState();
        }

        void StoragePropertiesDialog::browse()
        {
            std::filesystem::path start{ m_location.text().plainText() };
            std::error_code error;
            if (!std::filesystem::is_directory(start, error))
            {
                start = m_startFolder;
            }
            start.make_preferred();
            // The native picker changes the owner window's focus while the popup is still in use.
            m_browsing = true;
            const std::optional<std::filesystem::path> picked = Platform::pickFolder(
                &rootForm(), L"Select storage folder", start);
            m_browsing = false;
            if (picked)
            {
                m_location.text() = Text{ picked->wstring() };
                m_location.setRefusal({});
                m_location.invalidateFormAlign();
                locationChanged();
            }
        }

        void StoragePropertiesDialog::accept()
        {
            if (!hasLocation())
            {
                return;
            }
            const std::wstring_view text = m_location.text().plainText();
            if (text.find_first_of(L"\r\n") != std::wstring_view::npos
                || text.find(L'\0') != std::wstring_view::npos)
            {
                m_location.setRefusal(L"Enter a single folder location.");
                m_location.showRefusal();
                return;
            }
            std::filesystem::path path{ text };
            const std::wstring error = m_validate(path);
            if (!error.empty())
            {
                m_location.setRefusal(error);
                m_location.showRefusal();
                return;
            }
            const std::wstring_view name = m_name.text().plainText();
            if (!m_useFolderName && (name.find_first_of(L"\r\n") != std::wstring_view::npos
                || name.find(L'\0') != std::wstring_view::npos))
            {
                m_name.setRefusal(L"Enter a name on one line.");
                m_name.showRefusal();
                return;
            }
            if (!m_useFolderName)
            {
                m_acceptedName = name;
            }
            m_acceptedLocation = std::move(path);
            close();
        }

        StorageRemovalDialog::StorageRemovalDialog(Control& owner, const DocumentsFolder& storage,
            const bool canDelete)
            :
            MessageBoxBase{ owner, L"Remove storage", owner.appContext().fileLink(storage.directory()),
                drawDeleteFolder }
        {
            StackPanel& choices = messagePanel().createBottomBar<StackPanel>(
                Orientation::Vertical, Spacing{ 4.0f });
            const std::wstring label = std::wstring{ L"Remove " }.append(storage.name());
            m_disconnect = &choices.add<RadioButton>(
                Text{ label, L" from ", owner.appContext().appName().plainText() }
            );
            m_delete = &choices.add<RadioButton>(
                Text{ L"Also move the folder and its contents ", k_trashDestination }
            );
            m_disconnect->onGetState([this](GetStateEvent& event) {
                event.state.selected = !m_deleteFolder;
                event.stopPropagation();
            });
            m_disconnect->onClick([this](ClickEvent&) {
                select(false);
            });
            m_delete->onGetState([this, canDelete](GetStateEvent& event) {
                event.state.selected = m_deleteFolder;
                event.state.enabled = canDelete;
                event.stopPropagation();
            });
            m_delete->onClick([this, canDelete](ClickEvent&) {
                if (canDelete)
                {
                    select(true);
                }
            });
            addAnswer(DialogAnswer::Ok, [this](ClickEvent& event) {
                m_answer = m_deleteFolder ? StorageRemoval::DeleteFolder : StorageRemoval::Disconnect;
                event.closeForm();
            });
            addAnswer(DialogAnswer::Cancel, [](ClickEvent& event) {
                event.closeForm();
            });
            m_disconnect->makeCurrentItem();
        }

        StorageRemoval StorageRemovalDialog::execute()
        {
            runDialog();
            return m_answer;
        }

        void StorageRemovalDialog::drawDeleteFolder(DrawIconEvent& event)
        {
            drawStorageIcon(event);
            const FloatRect rect = event.iconRect();
            const float size = std::min(rect.width(), rect.height());
            const FloatPoint mark = { rect.left + size * 0.75f, rect.top + size * 0.73f };
            const float half = size * 0.18f;
            const float stroke = event.scaledStrokeWidth(Thickness::Thin);
            Graphics::PixelPath cross;
            cross.moveTo(mark.x - half, mark.y - half);
            cross.lineTo(mark.x + half, mark.y + half);
            cross.moveTo(mark.x + half, mark.y - half);
            cross.lineTo(mark.x - half, mark.y + half);
            event.canvas().drawPath(cross,
                { Graphics::PathDrawLayer::Stroke(event.surfaceRgb(), stroke * 3.0f) });
            event.canvas().drawPath(cross,
                { Graphics::PathDrawLayer::Stroke(event.inkRgb(InkWell::Red), stroke) });
        }

        void StorageRemovalDialog::select(const bool deleteFolder)
        {
            m_deleteFolder = deleteFolder;
            m_disconnect->invalidateState();
            m_delete->invalidateState();
        }

        using Path = std::filesystem::path;

        enum class Conflict
        {
            Cancel,
            Skip,
            KeepBoth,
            Replace
        };

        [[nodiscard]] Conflict resolveConflict(Control& owner, Text message, const bool directory,
            const bool canReplace, bool& applyToAll)
        {
            PropertiesDialog dialog{ owner, directory ? L"Folder already exists" : L"File already exists",
                L"Keep both" };
            dialog.setPlacement(FormPlacement::Center, owner.form().geometry());
            if (canReplace && directory)
            {
                message << k_endLine << L"Replace deletes the entire destination folder, including hidden files.";
            }
            if (!canReplace)
            {
                message << k_endLine << L"This item cannot be replaced.";
            }
            dialog.fields().createBody<LabelWithTextLayout>(std::move(message),
                MaxSize{ 420.0f, k_maxFloat }, WordWrap::Yes);
            CheckBox& apply = dialog.fields().createBottomBar<CheckBox>(L"Apply to all similar conflicts");
            apply.onGetState([&applyToAll](GetStateEvent& event) {
                event.state.selected = applyToAll;
                event.stopPropagation();
            });
            apply.onClick([&apply, &applyToAll](ClickEvent&) {
                applyToAll = !applyToAll;
                apply.invalidateState();
            });
            Conflict answer = Conflict::Cancel;
            const auto connect = [&answer](Button& button, const Conflict choice) {
                button.onClick([&answer, choice](ClickEvent& event) {
                    answer = choice;
                    event.closeForm();
                });
            };
            connect(dialog.acceptButton(), Conflict::KeepBoth);
            connect(dialog.answers().add<Button>(L"Skip", HorizontalTextAnchor::Center), Conflict::Skip);
            if (canReplace)
            {
                connect(dialog.answers().add<Button>(L"Replace", HorizontalTextAnchor::Center), Conflict::Replace);
            }
            dialog.execute();
            return answer;
        }

        struct TransferItem
        {
            Path source;
            Path target;
            bool replace{};
            PageData* page{};
            FileOperations::Result result{};
        };

        using TransferItems = std::vector<TransferItem>;

        void runTransfer(Control& owner, TransferItems& items, const bool move)
        {
            FileOperations::Progress progress;
            std::atomic_size_t index{};
            const auto operation = move ? FileOperations::Operation::Move : FileOperations::Operation::Copy;
            std::future<void> work = std::async(std::launch::async, [&]() {
                for (TransferItem& item : items)
                {
                    if (progress.cancel)
                    {
                        break;
                    }
                    item.result = FileOperations::transfer(item.source, item.target, operation, item.replace, progress);
                    ++index;
                }
            });
            if (work.wait_for(std::chrono::milliseconds{ 120 }) != std::future_status::ready)
            {
                PropertiesDialog dialog{ owner, move ? L"Moving items" : L"Copying items", L"Cancel" };
                dialog.setPlacement(FormPlacement::Center, owner.form().geometry());
                Label& label = dialog.fields().createBody<Label>(MinSize{ 320.0f, 0.0f });
                dialog.acceptButton().onClick([&dialog](ClickEvent&) {
                    dialog.close();
                });
                UiTimer timer;
                timer.onTick([&](TimerEvent&) {
                    if (work.wait_for(std::chrono::seconds{ 0 }) == std::future_status::ready)
                    {
                        dialog.close();
                        return;
                    }
                    label.text().clear();
                    label.text() << std::format(L"{} of {} items completed, {} files copied, {} KiB",
                        index.load(), items.size(), progress.files.load(), progress.bytes.load() / 1024);
                    label.invalidateFormAlign();
                    timer.start(MilliSeconds{ 90u });
                });
                timer.start(MilliSeconds{ 0u });
                dialog.execute();
                progress.cancel = true;
            }
            work.get();
        }

        class FolderSidebar final : public ScrollBox
        {
        public:
            using ScrollBox::ScrollBox;
        protected:
            ScaledSize bodyExtent() const override
            {
                ScaledSize size = ScrollBox::bodyExtent();
                size.x = std::max(size.x, body()->scaledWidth());
                return size;
            }

            void scrollChildIntoView(Control& item, FloatRect rect) override
            {
                // Tree rows span the whole tree. Reveal the indented label and its toggle.
                rect.left += scaler().scaleF(TreeRows::indent(item.tag().value));
                rect.right = std::min(rect.right, rect.left + scaler().scaleF(140.0f));
                ScrollBox::scrollChildIntoView(item, rect);
            }
        };

        class BrowserStorage final : public DocumentsFolder
        {
        public:
            using DocumentsFolder::relocate;
            using DocumentsFolder::stopWatching;
            using DocumentsFolder::directoryUnchanged;
        public:
            BrowserStorage(DocumentsFolder& source, const std::filesystem::path&, bool readOnly);
        public:
            [[nodiscard]] DocumentDescriptionReader descriptionReader() const override
                { return m_source.descriptionReader(); }
            void checkNameShape(AcceptEditEvent&, std::wstring_view stem) const override;
            bool readDocument(const std::filesystem::path&, Dom::DomNodeBase&) const override;
            bool writeDocument(const Dom::DomNodeBase&, const std::filesystem::path&) const override;
            bool writeDocument(const Dom::DomNodeBase&, const std::filesystem::path&,
                std::error_code&) const override;
            bool isEdited(const std::filesystem::path&) const override;
            void drawIcon(std::wstring_view fileName, DrawIconEvent&) override;
        private:
            DocumentsFolder& m_source;
        };

        BrowserStorage::BrowserStorage(DocumentsFolder& source, const std::filesystem::path& path,
            const bool readOnly)
            :
            DocumentsFolder{ path, source.kind() },
            m_source{ source }
        {
            setReadOnly(readOnly);
        }

        void BrowserStorage::checkNameShape(AcceptEditEvent& event, const std::wstring_view stem) const
        {
            m_source.checkNameShape(event, stem);
        }

        bool BrowserStorage::readDocument(const std::filesystem::path& path,
            Dom::DomNodeBase& document) const
        {
            std::error_code error;
            return !path.empty() && path == fileOf(path.filename().wstring()) && directoryUnchanged(error)
                && std::filesystem::is_regular_file(std::filesystem::symlink_status(path, error))
                && m_source.readDocument(path, document);
        }

        bool BrowserStorage::writeDocument(const Dom::DomNodeBase& document,
            const std::filesystem::path& path) const
        {
            std::error_code error;
            return writeDocument(document, path, error);
        }

        bool BrowserStorage::writeDocument(const Dom::DomNodeBase& document,
            const std::filesystem::path& path, std::error_code& error) const
        {
            return canWriteFile(path, error) && m_source.writeDocument(document, path, error);
        }

        bool BrowserStorage::isEdited(const std::filesystem::path& path) const
        {
            return m_source.isEdited(path);
        }

        void BrowserStorage::drawIcon(const std::wstring_view fileName, DrawIconEvent& event)
        {
            m_source.drawIcon(fileName, event);
        }

        [[nodiscard]] bool sameDirectory(const std::filesystem::path& left,
            const std::filesystem::path& right)
        {
            std::error_code error;
            return left == right || std::filesystem::equivalent(left, right, error);
        }

        [[nodiscard]] bool atOrBelow(const std::filesystem::path& path, const std::filesystem::path& ancestor)
        {
            return FileOperations::containsPath(ancestor, path);
        }

        [[nodiscard]] bool isStorageId(std::wstring_view id)
        {
            constexpr std::wstring_view legacyPrefix = L"storage-";
            if (id.starts_with(k_storagePrefix))
            {
                id.remove_prefix(k_storagePrefix.size());
            }
            else if (id.starts_with(legacyPrefix))
            {
                id.remove_prefix(legacyPrefix.size());
            }
            else
            {
                return false;
            }
            return !id.empty() && std::ranges::all_of(id, [](const wchar_t digit) {
                return digit >= L'0' && digit <= L'9';
            });
        }

        [[nodiscard]] bool savedTabsUseStorage(BrowserSettings& settings, const std::wstring_view id)
        {
            const std::wstring storagePath = pagePathOfDocument(id);
            const auto usesStorage = [&storagePath](const std::wstring& spelling) {
                const std::optional<Url> url = Url::Parse(spelling);
                if (!url)
                {
                    return false;
                }
                const std::wstring_view path = url->path();
                return path.substr(0, path.find(L'/', 1)) == storagePath;
            };
            for (const Dom::Section& tab : settings.openTabs())
            {
                if (usesStorage((tab / ConfigNames::Path).get<std::wstring>()))
                {
                    return true;
                }
                const Dom::Section& config =
                    settings.tabConfig((tab / ConfigNames::Id).get<std::wstring>());
                for (const std::wstring_view history : { ConfigNames::BackVisits, ConfigNames::ForwardVisits })
                {
                    for (const Dom::Section& visit : (config / history).as<VisitEntries>())
                    {
                        if (usesStorage((visit / ConfigNames::Url).get<std::wstring>()))
                        {
                            return true;
                        }
                    }
                }
            }
            return false;
        }
    }

    class DocumentsBrowserBase::FolderTree final : public TreeView, public DocumentsFolder::IListener
    {
    public:
        using PickFolder = std::function<void(const std::wstring&)>;
    public:
        FolderTree(const CreateParams&, DocumentsBrowserBase&, PickFolder pick = {});
        ~FolderTree() override;
    public:
        void follow(const PageData*);
        void rebuild();
        void disconnect();
        [[nodiscard]] std::wstring rowPath(Control* hit, Control*& row) const;
        void expand(Control* row);
    private:
        void documentsFolderChanged() override;
        void addBranch(TreeNode* parent, const std::wstring& path, std::wstring_view caption,
            const std::filesystem::path& directory);
        [[nodiscard]] const FilePaths& watch(const std::wstring& path);
        void populate(TreeNode&, const std::wstring& path);
        void connectRow(Control&, const std::wstring& path, TreeNode* branch = nullptr);
    private:
        DocumentsBrowserBase& m_browser;
        PickFolder m_pick{};
        std::wstring m_target{};
        std::set<std::wstring> m_expanded{};
        struct Row
        {
            std::wstring path;
            TreeNode* branch{};
        };
        std::map<Control*, Row> m_rows{};
        std::map<DocumentsFolder*, FilePaths> m_watched{};
        bool m_collapsed{};
        UiTimer m_refresh{};
    };

    DocumentsBrowserBase::FolderTree::FolderTree(const CreateParams& params, DocumentsBrowserBase& browser,
        PickFolder pick)
        :
        TreeView{ params, Padding{ 4.0f }, VerticalAlign::Top },
        m_browser{ browser },
        m_pick{ std::move(pick) }
    {
        m_refresh.onTick([this](TimerEvent&) {
            // Saving a document also raises a directory notification. Keep the tree and its
            // keyboard focus in place when the set of child folders has not changed.
            if (m_collapsed || std::ranges::any_of(m_watched, [](const auto& item) {
                return item.first->subfolders() != item.second;
            }))
            {
                rebuild();
            }
        });
    }

    DocumentsBrowserBase::FolderTree::~FolderTree()
    {
        disconnect();
    }

    void DocumentsBrowserBase::FolderTree::follow(const PageData* page)
    {
        while (page && page->parent && !m_browser.isFolderPage(*page))
        {
            page = page->parent;
        }
        m_target = page ? page->path() : std::wstring{};
        // Reveal the selected row without changing its own expansion state.
        const PageData* ancestor = page ? page->parent : nullptr;
        while (ancestor && ancestor->parent)
        {
            m_expanded.insert(ancestor->path());
            ancestor = ancestor->parent;
        }
        rebuild();
    }

    void DocumentsBrowserBase::FolderTree::rebuild()
    {
        m_refresh.stop();
        m_collapsed = false;
        disconnect();
        m_rows.clear();
        setCurrentItem(nullptr);
        clearControls();
        if (parent()->visible())
        {
            TreeItem& home = addItem(Text{ InTextIcon{ 16.0f, Icons::HomeIcon::drawBlock }, Space{ 6.0f }, L"Home" });
            connectRow(home, {});
            for (const StorageTile& storage : m_browser.m_storageTiles)
            {
                if (m_pick && !storage.folder->canWrite())
                {
                    continue;
                }
                addBranch(nullptr, pagePathOfDocument(storage.id), storage.folder->name(),
                    storage.folder->directory());
            }
        }
        // Each live watch uses a thread on Windows. Keep only the ones a list or branch needs.
        for (const StorageEntry& entry : m_browser.m_storages)
        {
            for (const auto& [relative, folder] : entry.subfolders)
            {
                if (folder->listeners().empty())
                {
                    static_cast<BrowserStorage&>(*folder).stopWatching();
                }
            }
        }
    }

    std::wstring DocumentsBrowserBase::FolderTree::rowPath(Control* hit, Control*& row) const
    {
        for (Control* part = hit; part && part != this; part = part->parent())
        {
            if (const auto found = m_rows.find(part); found != m_rows.end())
            {
                row = part;
                return found->second.path;
            }
        }
        return {};
    }

    void DocumentsBrowserBase::FolderTree::expand(Control* row)
    {
        const auto found = m_rows.find(row);
        if (found != m_rows.end() && found->second.branch)
        {
            found->second.branch->header().setExpanded(true);
        }
    }

    void DocumentsBrowserBase::FolderTree::documentsFolderChanged()
    {
        m_refresh.start(MilliSeconds{ 0u });
    }

    void DocumentsBrowserBase::FolderTree::disconnect()
    {
        for (const auto& [folder, children] : m_watched)
        {
            folder->listeners().erase(this);
        }
        m_watched.clear();
    }

    void DocumentsBrowserBase::FolderTree::addBranch(TreeNode* parent, const std::wstring& path,
        const std::wstring_view caption, const std::filesystem::path& directory)
    {
        const InTextIcon icon{ 16.0f, drawStorageIcon };
        bool hasChildren = true;
        if (path == m_target || m_expanded.contains(path))
        {
            hasChildren = !watch(path).empty();
        }
        else if (parent)
        {
            std::error_code error;
            using Iterator = std::filesystem::directory_iterator;
            hasChildren = false;
            for (Iterator child{ directory, error }; !error && child != Iterator{}; child.increment(error))
            {
                std::error_code statusError;
                if (std::filesystem::is_directory(child->symlink_status(statusError)))
                {
                    hasChildren = true;
                    break;
                }
            }
        }
        if (!hasChildren)
        {
            Text label{ icon, Space{ 6.0f }, caption };
            connectRow(parent ? parent->addItem(label) : addItem(label), path);
            return;
        }
        HeaderText text{ icon, Space{ 6.0f }, caption };
        TreeNode& branch = parent ? parent->addNode(text) : addNode(text);
        branch.header().setExpanded(false);
        branch.onFetchRows([this, path](FetchRowsEvent& event) {
            populate(event.node, path);
        });
        branch.header().connectEvent<ToggleExpandedEvent>([this, path](ToggleExpandedEvent& event) {
            if (event.expanded())
            {
                m_expanded.insert(path);
            }
            else
            {
                m_expanded.erase(path);
                m_collapsed = true;
                m_refresh.start(MilliSeconds{ 0u });
            }
        });
        branch.header().setExpanded(m_expanded.contains(path));
        connectRow(branch.header(), path, &branch);
    }

    const FilePaths& DocumentsBrowserBase::FolderTree::watch(const std::wstring& path)
    {
        static const FilePaths empty{};
        PageData* page = m_browser.findPageData(path);
        if (!page || !m_browser.isFolderPage(*page))
        {
            return empty;
        }
        DocumentsFolder& folder = m_browser.storageFolder(*page);
        if (!folder.available())
        {
            return empty;
        }
        folder.listeners().insert(this);
        return m_watched.try_emplace(&folder, folder.subfolders()).first->second;
    }

    void DocumentsBrowserBase::FolderTree::populate(TreeNode& node, const std::wstring& path)
    {
        for (const std::filesystem::path& child : watch(path))
        {
            const std::wstring name = child.filename().wstring();
            addBranch(&node, path + L"/" + name, name, child);
        }
    }

    void DocumentsBrowserBase::FolderTree::connectRow(Control& row, const std::wstring& path,
        TreeNode* branch)
    {
        m_rows.emplace(&row, Row{ path, branch });
        const std::size_t depth = std::ranges::count(path, L'/');
        row.setTag(Tag{ depth ? depth - 1 : 0 });
        row.onClick([this, path](ClickEvent& event) {
            if (m_pick)
            {
                m_target = path;
                m_pick(path);
                return;
            }
            if (event.modifiers.ctrl || event.modifiers.alt)
            {
                m_browser.addTab(Url{ path }, SelectTab::No);
            }
            else
            {
                m_browser.goToLater(Url{ path });
            }
        });
        row.onNestedMiddleClick([this, path](NestedMiddleClickEvent& event) {
            if (m_pick)
            {
                return;
            }
            event.stopPropagation();
            m_browser.addTab(Url{ path }, SelectTab::No);
        });
        if (m_target == path)
        {
            setCurrentItem(row);
            row.scrollIntoViewOnAlign();
        }
    }

    DocumentPropertiesPanel::DocumentPropertiesPanel(const CreateParams& params)
        :
        TabbedBox{ params, TabsOrientation::HorizontalTop },
        m_generalPage{ pageControl().add<ScrollBox>(ScrollBars::Auto).createBody<StackPanel>(
            Orientation::Vertical,
            VerticalAlign::Top,
            Padding{ 12.0f },
            Spacing{ 8.0f }
        ) }
    {
        pageControl().setRadius(0.0f);
        pageControl().setBorder(Thickness::None);
        pageControl().setPageSizing(PageSizing::WidestPage);
        strip().addTab(L"General", Page{ m_generalPage.parentAs<ScrollBox>() }).select();
    }

    bool DocumentPropertiesPanel::readProperties(const DocumentPropertiesTarget&, Control&)
    {
        return true;
    }

    bool DocumentPropertiesPanel::writeProperties(const DocumentPropertiesTarget&, Control&)
    {
        return true;
    }

    void DocumentPropertiesPanel::propertiesChanged()
    {
        emitEvent<PropertiesChangedEvent>(*this);
    }

    DocumentsBrowserBase::~DocumentsBrowserBase()
    {
        // The pages go while the browser still stands: a page reaches the tab it was built on
        // from its own destructor.
        m_expandTimer.stop();
        m_targetGone = {};
        m_fileDrag = {};
        m_clipboardChanged = {};
        m_focusChanged = {};
        m_tree = nullptr;
        clearControls();
    }

    void DocumentsBrowserBase::initialize(BrowserSettings& settings)
    {
        Dom::Section& config = settings.appConfig();
        const Dom::DomNodeBase* stored = config.child(k_storages);
        const bool primaryReadOnly = stored && (config / k_primaryReadOnly).get<bool>();
        const std::wstring primaryName = stored ? (config / k_primaryName).get<std::wstring>()
            : std::wstring{};
        m_storages.push_back({
            .id = std::wstring{ k_primaryStorageId },
            .folder = makeStorage(m_folder.directory(), primaryReadOnly || m_folder.readOnly(),
                primaryName),
            .userReadOnly = primaryReadOnly
        });
        m_missingStorage = makeStorage({}, true);
        m_missingStorage->detach();

        if (stored)
        {
            if ((config / k_primaryRemoved).get<bool>())
            {
                m_storages.front().folder->detach();
            }
            for (const Dom::Section& entry : stored->as<StorageSettings>())
            {
                std::wstring id = (entry / ConfigNames::Id).get<std::wstring>();
                std::wstring location = (entry / k_location).get<std::wstring>();
                if (location.empty())
                {
                    location = (entry / ConfigNames::Path).get<std::wstring>();
                }
                const std::filesystem::path path{ location };
                if (!isStorageId(id) || storageEntry(id) || !path.is_absolute())
                {
                    continue;
                }
                const bool fromDefaults = (entry / k_fromDefaults).get<bool>();
                const bool removed = (entry / k_removed).get<bool>();
                const bool inactiveDefault = fromDefaults && !removed && !storageDefault(path);
                const bool duplicatePath = std::ranges::any_of(m_storages, [&path](const StorageEntry& item) {
                    return item.folder->available() && sameDirectory(item.folder->directory(), path);
                });
                if (duplicatePath && !removed && !inactiveDefault)
                {
                    continue;
                }
                const bool userReadOnly = (entry / k_readOnly).get<bool>();
                m_storages.push_back({
                    .id = std::move(id),
                    .folder = makeStorage(path, userReadOnly,
                        (entry / k_name).get<std::wstring>()),
                    .userReadOnly = userReadOnly,
                    .fromDefaults = fromDefaults,
                    .inactiveDefault = inactiveDefault
                });
                if (removed || inactiveDefault)
                {
                    m_storages.back().folder->detach();
                }
            }
        }
        bool addedDefaults = false;
        for (const StorageDefault& storage : m_folder.defaultStorages())
        {
            if (!storage.location.is_absolute() || std::ranges::any_of(m_storages, [&storage](const StorageEntry& entry) {
                return sameDirectory(entry.folder->directory(), storage.location);
            }))
            {
                continue;
            }
            addStorage(settings, storage.location, false, {}).fromDefaults = true;
            addedDefaults = true;
        }
        if (addedDefaults)
        {
            storeStorages(config);
        }
        updateStorageAccess();
        collectStorageTiles();
        createExplorer(config);
        m_storageRefresh.onTick([this](TimerEvent&) {
            refreshStoragePages();
        });
        BrowserControl::initialize(settings);
        m_expandTimer.onTick([this](TimerEvent&) {
            m_tree->expand(m_dropTarget);
        });
        m_fileDrag = form().onFileDrag([this](FileDragEvent& event) {
            fileDrag(event);
        });
        form().window().enableFileDrops();
        m_clipboardChanged = formContext().clipboard().events()
            .connect<Transfer::ClipboardChangeEvent>([this](Transfer::ClipboardChangeEvent&) {
                if (!m_cutFiles.empty() && formContext().clipboard().generation() != m_cutGeneration)
                {
                    m_cutFiles.clear();
                    refreshCutItems();
                }
            });
    }

    Dom::Dt::Section DocumentsBrowserBase::storageSettingsSchema()
    {
        using namespace Dom::Dt;
        return {
            Value{ k_sidebarWidth, k_defaultWidth },
            Value{ k_sidebarVisible, true },
            Value{ k_storageListMode, listViewModeName(k_defaultDocumentListViewMode) },
            Value{ k_fileListMode, listViewModeName(k_defaultDocumentListViewMode) },
            Value{ k_primaryRemoved, false },
            Value{ k_primaryReadOnly, false },
            Value{ k_primaryName, L"" },
            Sequence{
                k_storages,
                Section{
                    Value{ ConfigNames::Id, L"" },
                    Value{ k_name, L"" },
                    Value{ k_location, L"" },
                    Value{ ConfigNames::Path, L"" },
                    Value{ k_readOnly, false },
                    Value{ k_fromDefaults, false },
                    Value{ k_removed, false }
                }
            }
        };
    }

    DocumentsFolder& DocumentsBrowserBase::storageFolder(const PageData& data) const
    {
        if (isHomePage(data))
        {
            return *m_storages.front().folder;
        }
        const PageData* root = &data;
        while (root->parent && root->parent->parent)
        {
            root = root->parent;
        }
        const StorageEntry* entry = storageEntry(isStoragePage(*root) ? root->name : k_primaryStorageId);
        if (!entry || !entry->folder->available())
        {
            return *m_missingStorage;
        }
        const PageData* directory = isFolderPage(data) ? &data : data.parent;
        std::filesystem::path relative;
        for (const PageData* part = directory; part && part->parent && part != root; part = part->parent)
        {
            if (entry->folder->fileOf(part->name).empty())
            {
                return *m_missingStorage;
            }
            relative = relative.empty() ? std::filesystem::path{ part->name } : part->name / relative;
        }
        std::error_code error;
        DocumentsFolder* folder = folderAt(*entry, relative, error);
        return folder ? *folder : *m_missingStorage;
    }

    DocumentsBrowserBase::WritableStorages DocumentsBrowserBase::writableStorages() const
    {
        WritableStorages result{};
        for (const StorageEntry& entry : m_storages)
        {
            if (entry.folder->canWrite())
            {
                result.push_back(entry.folder.get());
            }
        }
        return result;
    }

    std::wstring DocumentsBrowserBase::documentPath(const DocumentsFolder& storage,
        const std::wstring_view relativeName) const
    {
        if (!storage.available() || relativeName.empty())
        {
            return {};
        }
        const std::filesystem::path relative{ relativeName };
        if (relative.has_root_path() || std::ranges::any_of(relative, [&storage](const auto& part) {
            return storage.fileOf(part.wstring()).empty();
        }))
        {
            return {};
        }
        for (const StorageEntry& entry : m_storages)
        {
            if (entry.folder.get() == &storage)
            {
                return pagePathOfDocument(entry.id).append(L"/").append(relative.generic_wstring());
            }
            const std::filesystem::path parent = storage.directory().lexically_relative(entry.folder->directory());
            const auto found = entry.subfolders.find(parent);
            if (found != entry.subfolders.end() && found->second.get() == &storage)
            {
                return pagePathOfDocument(entry.id).append(L"/").append((parent / relative).generic_wstring());
            }
        }
        return {};
    }

    DocumentsFolder* DocumentsBrowserBase::writableFolder(const std::filesystem::path& path,
        std::error_code& error) const
    {
        error.clear();
        const StorageEntry* closest{};
        for (const StorageEntry& entry : m_storages)
        {
            if (entry.folder->available() && atOrBelow(path, entry.folder->directory())
                && (!closest || atOrBelow(entry.folder->directory(), closest->folder->directory())))
            {
                closest = &entry;
            }
        }
        if (!closest)
        {
            return nullptr;
        }
        const std::filesystem::path& root = closest->folder->directory();
        DocumentsFolder* folder = path == root ? closest->folder.get()
            : folderAt(*closest, path.lexically_relative(root), error);
        return folder && folder->canWrite() && static_cast<BrowserStorage&>(*folder).directoryUnchanged(error)
            ? folder : nullptr;
    }

    std::optional<Url> DocumentsBrowserBase::resolveAddress(std::wstring_view address) const
    {
        if (address.empty() || address == L"/")
        {
            return Url{};
        }
        if (address.find_first_of(L"\r\n") != address.npos || address.find(L'\0') != address.npos)
        {
            return std::nullopt;
        }
        std::wstring mapped;
        const std::filesystem::path native{ address };
        if (native.is_absolute())
        {
            for (const StorageTile& storage : m_storageTiles)
            {
                const std::filesystem::path& root = storage.folder->directory();
                if (atOrBelow(native, root))
                {
                    if (native == root)
                    {
                        return Url{ pagePathOfDocument(storage.id) };
                    }
                    const std::wstring relative = native.lexically_relative(root).generic_wstring();
                    mapped = Url{ pagePathOfDocument(storage.id) + L"/" + relative }.str();
                    address = mapped;
                    break;
                }
            }
        }
        const std::optional<Url> parsed = Url::Parse(address);
        const bool encoded = parsed && !parsed->authority() && parsed->scheme().empty();
        std::wstring path = encoded ? parsed->path() : std::wstring{ address };
        std::ranges::replace(path, L'\\', L'/');
        if (path.ends_with(L'/'))
        {
            path.pop_back();
        }
        if (!path.starts_with(L'/'))
        {
            path.insert(0, L"/");
        }
        const std::size_t separator = path.find(L'/', 1);
        const std::wstring id = path.substr(1, separator - 1);
        const StorageEntry* entry = storageEntry(id);
        if (!entry)
        {
            for (const StorageTile& storage : m_storageTiles)
            {
                if (storage.folder->name() == id)
                {
                    if (entry)
                    {
                        return std::nullopt;
                    }
                    entry = storageEntry(storage.id);
                }
            }
        }
        if (!entry || !entry->folder->available() || entry->folder->directory().empty())
        {
            return std::nullopt;
        }
        if (separator == path.npos)
        {
            return Url{ pagePathOfDocument(entry->id) };
        }
        const std::filesystem::path relative{ path.substr(separator + 1) };
        const DocumentsFolder& root = *entry->folder;
        std::error_code error;
        if (root.subdirectory(relative, error).empty())
        {
            const std::wstring name = relative.filename().wstring();
            if (!name.ends_with(m_folder.kind().extension) || root.fileOf(name).empty()
                || (!relative.parent_path().empty() && root.subdirectory(relative.parent_path(), error).empty())
                || !std::filesystem::is_regular_file(std::filesystem::symlink_status(root.directory() / relative, error)))
            {
                return std::nullopt;
            }
        }
        return Url{ documentPath(root, relative.generic_wstring()), encoded ? parsed->fragment() : L"" };
    }

    void DocumentsBrowserBase::editStorage(Control& owner, DocumentsFolder* storage)
    {
        if (!storage && !appContext().configFolderExists() && !allowSettingsStorage(owner))
        {
            return;
        }
        const std::filesystem::path path = storage ? storage->directory() : std::filesystem::path{};
        const auto edited = std::ranges::find_if(m_storages, [storage](const StorageEntry& entry) {
            return entry.folder.get() == storage;
        });
        StoragePropertiesDialog dialog{
            owner,
            storage ? L"Storage properties" : L"Add storage",
            path,
            storage ? std::wstring_view{ storage->customName() } : std::wstring_view{},
            m_folder.directory(),
            edited != m_storages.end() && edited->userReadOnly,
            [this, storage](std::filesystem::path& selected) {
                return storagePathError(selected, storage);
            },
            [this, storage](const std::filesystem::path& location) {
                return requiresReadOnly(location, storage);
            }
        };
        dialog.execute();
        if (dialog.location().empty())
        {
            return;
        }

        if (storage && sameDirectory(storage->directory(), dialog.location()))
        {
            const StorageDefault* preset = storageDefault(path);
            storage->setName(dialog.customName().empty() && preset ? preset->name : dialog.customName());
            if (edited != m_storages.end())
            {
                edited->userReadOnly = dialog.userReadOnly();
                if (PageData* page = homePageData().findSubItem(edited->id))
                {
                    setPageTitle(*page, storage->name());
                }
            }
            storageChanged({});
            return;
        }
        const std::wstring id = addStorage(settings(), dialog.location(),
            dialog.userReadOnly(), dialog.customName()).id;
        if (storage)
        {
            storage->detach();
        }
        storageChanged(id);
    }

    void DocumentsBrowserBase::removeStorage(Control& owner, DocumentsFolder& storage)
    {
        if (!storage.available())
        {
            return;
        }
        std::error_code error;
        StorageRemovalDialog dialog{ owner, storage, !storageToDelete(storage, error).empty() };
        const StorageRemoval answer = dialog.execute();
        if (answer == StorageRemoval::Cancel)
        {
            return;
        }
        if (answer == StorageRemoval::DeleteFolder)
        {
            const std::filesystem::path path = storageToDelete(storage, error);
            if (path.empty())
            {
                Text message{ Icons::messageText(MessageIcon::Error, L"Cannot move "),
                    owner.appContext().fileLink(storage.directory()), L" ", k_trashDestination, L"." };
                if (error)
                {
                    message << L" " << errorDescription(error);
                }
                ContextMessage::show(owner, std::move(message));
                return;
            }
            std::wstring nativeMessage;
            if (!FileOperations::moveToTrash(path, error, &nativeMessage))
            {
                ContextMessage::show(owner, Text{ Icons::messageText(MessageIcon::Error, L"Could not move "),
                    owner.appContext().fileLink(path), L" ", k_trashDestination, L". ",
                    nativeMessage.empty() ? errorDescription(error) : nativeMessage });
                return;
            }
        }
        storage.detach();
        storageChanged({});
    }

    void DocumentsBrowserBase::showDocumentProperties(Control& owner,
        const DocumentPropertiesTarget target)
    {
        const bool closeOnly = target.page || !target.storage.canWriteFile(target.file);
        const std::wstring fileName = target.file.empty() && target.page
            ? target.page->pageData().name : target.file.filename().wstring();
        const std::wstring title = std::format(L"{} - {} properties", fileName,
            capitalized(target.storage.kind().noun));
        DocumentPropertiesDialog dialog{ owner, title, closeOnly };
        DocumentPropertiesPanel& panel = createDocumentPropertiesPanel(dialog.fields());
        const DocumentsFolder* root = &target.storage;
        for (const StorageEntry& entry : m_storages)
        {
            const std::filesystem::path relative = target.storage.directory().lexically_relative(entry.folder->directory());
            const auto found = entry.subfolders.find(relative);
            if (found != entry.subfolders.end() && found->second.get() == &target.storage)
            {
                root = entry.folder.get();
                break;
            }
        }
        addFileProperties(panel.generalPage(), target, fileName, root->name());
        if (!panel.readProperties(target, owner))
        {
            return;
        }
        if (!closeOnly)
        {
            dialog.saveOnAccept(panel, target);
        }
        dialog.execute();
    }

    void DocumentsBrowserBase::pathChanged(const PageData* page)
    {
        if (m_tree)
        {
            closeAddress();
            const bool inFolder = page && (isHomePage(*page) || isFolderPage(*page));
            m_foldersButton->setVisible(inFolder);
            leftBar()->setVisible(inFolder && m_showFolderTree);
            m_tree->follow(inFolder ? page : nullptr);
        }
    }

    void DocumentsBrowserBase::nestedKeyDown(KeyDownEvent& event)
    {
        const KeyModifiers keys = event.modifiers;
        if (m_address && m_address->isFocused() && event.key == Keys::Return)
        {
            event.handled = true;
            openAddress();
        }
        else if (m_address && m_address->isFocused() && event.key == Keys::Escape)
        {
            event.handled = true;
            closeAddress();
            FocusNavigator{ form() }.enterShown(pageControl());
        }
        else if (keys.empty() && event.key == Keys::Escape && !m_cutFiles.empty())
        {
            if (formContext().clipboard().generation() == m_cutGeneration)
            {
                setFileClipboard({}, false, event.stamp);
                event.handled = true;
            }
        }
        else if (!keys.shift && ((keys.ctrl && !keys.alt && event.key == L'L')
            || (keys.alt && !keys.ctrl && event.key == L'D')))
        {
            event.handled = true;
            editAddress();
        }
        else if (keys.ctrl && keys.shift && !keys.alt && event.key == L'N'
            && currentPage() && currentPage()->tag().value == k_homePageTag)
        {
            event.handled = true;
            if (!event.isRepeat)
            {
                static_cast<DocumentsHomePageBase&>(*currentPage()).createNewFolder();
            }
        }
        else if (keys.empty() && event.key == Keys::F5)
        {
            event.handled = true;
            refreshFolders();
        }
        else if (keys.alt && !keys.ctrl && !keys.shift && event.key == Keys::Up && currentPage()
            && currentPage()->pageData().parent)
        {
            event.handled = true;
            goToLater(Url{ currentPage()->pageData().parent->path() });
        }
        else
        {
            BrowserControl::nestedKeyDown(event);
        }
    }

    void DocumentsBrowserBase::nestedAdjustTooltip(AdjustTooltipEvent& event)
    {
        if (m_desktopHint.empty())
        {
            BrowserControl::nestedAdjustTooltip(event);
            return;
        }
        event.text = m_desktopHint;
        event.placement = FormPlacement::BottomLeft;
        event.anchorRect = FloatRect::FromDimensions(m_hintPosition, {});
        event.hideOnUserInput = false;
    }

    DocumentPropertiesPanel& DocumentsBrowserBase::createDocumentPropertiesPanel(Panel& parent)
    {
        return parent.createBody<DocumentPropertiesPanel>();
    }

    std::optional<std::wstring> DocumentsBrowserBase::canonicalPagePath(
        const std::wstring_view path) const
    {
        if (path == ConfigNames::HomePath)
        {
            return std::wstring{};
        }
        constexpr std::wstring_view legacyPrimaryPath = L"/storage-primary";
        if (path.substr(0, path.find(L'/', 1)) == legacyPrimaryPath)
        {
            return pagePathOfDocument(k_primaryStorageId).append(path.substr(legacyPrimaryPath.size()));
        }
        if (path.starts_with(ConfigNames::HomePath)
            && path.find(L'/', ConfigNames::HomePath.size()) == std::wstring_view::npos
            && path.ends_with(m_folder.kind().extension))
        {
            return pagePathOfDocument(k_primaryStorageId).append(path);
        }
        return std::nullopt;
    }

    void DocumentsBrowserBase::initPageData(PageData& data)
    {
        if (isHomePage(data))
        {
            data.title = appContext().appName().plainText();
            // Said here because this runs for every page as it is built, well before anything
            // asks for the list itself. It is what lets the home crumb carry a strip from the
            // start, while a document page carries none.
            data.fetchState = FetchState::HasChildren;
        }
        else if (isStoragePage(data))
        {
            const DocumentsFolder& storage = storageFolder(data);
            if (!storage.available())
            {
                data.title = L"Unavailable storage";
            }
            else
            {
                data.title = storage.name();
            }
            data.fetchState = FetchState::HasChildren;
        }
        else
        {
            // A directory may have the same suffix as a document. Keep its full name.
            std::error_code error;
            if (data.parent && isFolderPage(*data.parent) && (!data.name.ends_with(m_folder.kind().extension)
                || !storageFolder(*data.parent).subdirectory(data.name, error).empty()))
            {
                data.fetchState = FetchState::HasChildren;
            }
            else if (isDocumentPage(data))
            {
                data.title = std::filesystem::path{ data.name }.stem().wstring();
            }
        }
    }

    void DocumentsBrowserBase::fetchSubItems(PageData& data)
    {
        if (isHomePage(data))
        {
            for (const StorageTile& storage : m_storageTiles)
            {
                addSubItem(data, storage.id);
            }
            return;
        }
        if (!isFolderPage(data))
        {
            return;
        }
        DocumentsFolder& folder = storageFolder(data);
        for (const std::filesystem::path& child : folder.subfolders())
        {
            addSubItem(data, child.filename().wstring());
        }
        for (const std::filesystem::path& file : folder.files())
        {
            addSubItem(data, file.filename().wstring());
        }
    }

    IconSize DocumentsBrowserBase::pageIconSize(PageData& data)
    {
        return isHomePage(data) || isFolderPage(data) || isDocumentPage(data)
            ? k_pageIconSize : IconSize{ 0.0f };
    }

    ButtonViewMode DocumentsBrowserBase::rootCrumbViewMode() const
    {
        return ButtonViewMode::IconOnly;
    }

    void DocumentsBrowserBase::drawPageIcon(PageData& data, DrawIconEvent& event)
    {
        if (isHomePage(data))
        {
            Icons::HomeIcon::drawBlock(event);
        }
        else if (isFolderPage(data))
        {
            drawStorageIcon(event);
        }
        else if (isDocumentPage(data))
        {
            m_folder.drawIcon(data.name, event);
        }
    }

    bool DocumentsBrowserBase::canLeavePage(BrowserTab& tab, Control& initiator)
    {
        const DocumentsBasePage* page = static_cast<const DocumentsBasePage*>(tab.page());
        // A tab restored from settings and never opened has no page.
        if (!page || !page->hasUnsavedEdits())
            return true;

        Text message{};
        const std::filesystem::path file = documentFileOf(*tab.pageData());
        message << (file.empty() ? documentInQuestionText(tab.pageData()->displayTitle())
            : initiator.appContext().fileLink(file, tab.pageData()->displayTitle()))
            << L" has changes that are not saved.";
        // Under whatever leaving was asked from - the crumb, the Up button, the tab being closed -
        // so the question stands where the user is looking.
        MessageDialog dialog{ initiator, L"Unsaved changes", message, MessageIcon::Question };
        dialog.add(DialogAnswer::Save);
        dialog.add(DialogAnswer::Discard);
        dialog.add(DialogAnswer::Cancel);
        // Answered while the dialog is still standing: a save that did not reach the disk leaves
        // the question up, with what is being left still on screen behind it.
        dialog.onAnswer([page](DialogAnswerEvent& event) {
            if (event.answer == DialogAnswer::Save && !page->saveEdits(event.button))
                event.keepOpen();
        });
        const OptionalDialogAnswer answer = dialog.execute();

        // Save got here only by having saved. Discard is the only other way out - Cancel and a
        // dialog dismissed without an answer at all both mean stay.
        return answer == DialogAnswer::Save || answer == DialogAnswer::Discard;
    }

    bool DocumentsBrowserBase::canRenamePage(PageData& data)
    {
        if (isFolderPage(data) && !isStoragePage(data))
        {
            return canChangeFolder(storageFolder(*data.parent), storageFolder(data).directory());
        }
        return isDocumentPage(data) && storageFolder(data).canWriteFile(documentFileOf(data));
    }

    std::wstring DocumentsBrowserBase::renamePage(PageData& data, AcceptEditEvent& event)
    {
        const bool folder = isFolderPage(data) && !isStoragePage(data);
        const std::wstring stem{ event.text.plainText() };
        const std::wstring name = folder ? stem : m_folder.fileNameOf(stem);
        PageData* previous = data.parent ? data.parent->findSubItem(name) : nullptr;
        if (previous && previous != &data)
        {
            // A deleted item can still have a page in the browser's tree. Never give two
            // pages the same address or release a page that an open tab still uses.
            if (isPageInUse(*previous))
            {
                event.refuse(L"Close the tabs at that address before reusing its name.");
                return {};
            }
            std::erase_if(data.parent->items, [previous](const PageDataPtr& item) {
                return item.get() == previous;
            });
        }
        if (folder)
        {
            return renameSubfolder(data, event);
        }
        // Asked again as the name is taken, rather than trusted from the crumb that offered the
        // editor: the seconds an editor stands open are seconds for the file to have gone.
        const std::filesystem::path file = documentFileOf(data);
        if (file.empty())
        {
            event.refuse(std::wstring{ L"That " }.append(m_folder.kind().noun)
                .append(L" is no longer there."));
            return {};
        }
        // A document page is named by its file, so the rename settles the page's new name as
        // well - the extension is the file's to give, and it is not what the user typed.
        return storageFolder(data).renameFile(file, event);
    }

    void DocumentsBrowserBase::showPage(BrowserTab& tab)
    {
        TagValue needTag = 0ull;
        const PageData& data = *tab.pageData();
        DocumentsBasePage* tabPage{};
        if (tab.page())
        {
            tabPage = static_cast<DocumentsBasePage*>(tab.page());
        }
        if (isDocumentPage(data))
        {
            const bool hasRetainedDocument = tab.isOnRestoredPage()
                || (tabPage && &tabPage->pageData() == &data && tabPage->tag().value == k_documentPageTag);
            const bool filePage = data.name.ends_with(m_folder.kind().extension);
            needTag = storageFolder(data).available() || !filePage || hasRetainedDocument
                ? k_documentPageTag : k_homePageTag;
        }
        else if (isHomePage(data) || isFolderPage(data))
        {
            needTag = k_homePageTag;
        }

        std::wstring pathToSelect{};
        if (tabPage)
        {
            const TagValue tabTag = tabPage->tag().value;
            // **A page is built for one page data and holds it by reference**, so a tab that has
            // moved to a different one needs a new page even where the kind of page is the same.
            // Kept, the editor would go on showing the document it was built for, and saving to
            // that document's file, while the caption, the path and the tab all named the one
            // chosen.
            const bool pageDataChanged = &tabPage->pageData() != tab.pageData();
            if (tabTag != needTag || pageDataChanged)
            {
                // Only the home page lands on an item, and only it reads this.
                if ((tabTag == k_documentPageTag || isFolderPage(tabPage->pageData()))
                    && needTag == k_homePageTag
                    && tabPage->pageData().parent == tab.pageData())
                    pathToSelect = tabPage->pageData().path();
                tabPage = nullptr;
            }
        }

        if (!tabPage)
        {
            switch (needTag)
            {
                case k_homePageTag:
                {
                    DocumentsHomePageBase& homePage = createHomePage(tab);
                    // The page a tab is coming up from is the item to land on.
                    if (!pathToSelect.empty())
                        homePage.selectItemByPagePath(pathToSelect);
                    tabPage = &homePage;
                    break;
                }
                case k_documentPageTag:
                {
                    DocumentPage& documentPage = createDocumentPage(tab);
                    // The page reads its document out of the tab's view state, so the saved one
                    // is read into it first - unless the tab was restored onto this page, in
                    // which case the view state is the work that has not reached the file yet.
                    // See Documents#restored
                    if (!tab.isOnRestoredPage())
                        static_cast<void>(documentPage.loadDocument());
                    tabPage = &documentPage;
                    break;
                }
                default:
                    break;
            }
            if (tabPage)
                tabPage->restoreViewState();
        }
        else if (needTag == k_homePageTag)
        {
            static_cast<DocumentsHomePageBase&>(*tabPage).restoreListViewMode();
        }
        tab.setPage(tabPage);
    }

    IconSize DocumentsBrowserBase::tabIconSize(BrowserTab& tab)
    {
        return tab.pageData() ? pageIconSize(*tab.pageData()) : IconSize{ 0.0f };
    }

    void DocumentsBrowserBase::drawTabIcon(BrowserTab& tab, DrawIconEvent& event)
    {
        if (tab.pageData())
        {
            drawPageIcon(*tab.pageData(), event);
        }
    }

    bool DocumentsBrowserBase::isHomePage(const PageData& data)
    {
        return data.parent == nullptr;
    }

    bool DocumentsBrowserBase::isFolderPage(const PageData& data) const
    {
        return data.parent && (isStoragePage(data) || data.fetchState == FetchState::HasChildren);
    }

    DocumentStorageView DocumentsBrowserBase::listingView(const PageData& data) const
    {
        if (isHomePage(data))
        {
            return { m_missingStorage.get(), true };
        }
        return { &storageFolder(data), false };
    }

    const StorageTiles* DocumentsBrowserBase::storageTilesFor(const PageData& data) const
    {
        return isHomePage(data) ? &m_storageTiles : nullptr;
    }

    bool DocumentsBrowserBase::isDocumentPage(const PageData& data) const
    {
        return data.parent && !isFolderPage(data) && (isHomePage(*data.parent) || isFolderPage(*data.parent))
            && data.name.ends_with(m_folder.kind().extension);
    }

    std::filesystem::path DocumentsBrowserBase::documentFileOf(const PageData& data) const
    {
        if (!isDocumentPage(data))
            return {};
        const DocumentsFolder& storage = storageFolder(data);
        if (!storage.available())
        {
            return {};
        }
        std::filesystem::path result = storage.fileOf(data.name);
        std::error_code errorCode;
        if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(result, errorCode)))
            return {};
        return result;
    }

    bool DocumentsBrowserBase::openAt(const Path& path) const
    {
        for (const BrowserTab& tab : tabs())
        {
            if (!tab.pageData() || isHomePage(*tab.pageData()))
            {
                continue;
            }
            const PageData& page = *tab.pageData();
            const DocumentsFolder& folder = storageFolder(page);
            const Path file = isDocumentPage(page) ? folder.fileOf(page.name) : folder.directory();
            if (FileOperations::containsPath(path, file))
            {
                return true;
            }
        }
        return false;
    }

    bool DocumentsBrowserBase::canMoveFrom(const Path& source) const
    {
        return !requiresReadOnly(source) && std::ranges::none_of(m_storages, [&](const StorageEntry& entry) {
            return entry.folder->available() && FileOperations::containsPath(source, entry.folder->directory());
        });
    }

    void DocumentsBrowserBase::paintOverlay(PaintEvent& event)
    {
        BrowserControl::paintOverlay(event);
        if (m_dropTarget)
        {
            const FloatRect row = m_dropTarget->visibleRectInForm();
            const Color accent = event.accentRgb(InkGrade::Strong);
            event.canvas().fillRectangle(row, accent.withOpacity(0.18f));
            event.canvas().drawRectangle(row, accent, std::max(1.0f, event.scale(2.0f)));
        }
    }

    void DocumentsBrowserBase::setDropTarget(Control* target)
    {
        if (target == m_dropTarget)
        {
            return;
        }
        m_expandTimer.stop();
        m_targetGone = {};
        m_dropTarget = target;
        if (target)
        {
            m_targetGone = target->onDestroy([this](DestroyEvent&) {
                m_expandTimer.stop();
                m_dropTarget = nullptr;
                invalidate();
            });
            if (m_tree->containsNested(target))
            {
                m_expandTimer.start(MilliSeconds{ 500u });
            }
        }
        invalidate();
    }

    void DocumentsBrowserBase::fileDrag(FileDragEvent& event)
    {
        if (event.phase != FileDragPhase::Over)
        {
            m_desktopSourceName.clear();
            if (!m_desktopHint.empty())
            {
                m_desktopHint.clear();
                if (Tooltip::control() == this)
                {
                    Tooltip::stopAndHide();
                }
            }
        }
        if (event.phase == FileDragPhase::Leave)
        {
            setDropTarget(nullptr);
            return;
        }
        const Path directory = dropFolder(form().controlAtPoint(event.position), event, true);
        if (event.phase == FileDragPhase::Drop)
        {
            if (!directory.empty())
            {
                finishDrop(event, directory);
            }
            return;
        }
        if (!event.ask && m_desktopSourceName.empty() && !event.files.empty())
        {
            m_desktopSourceName = dragSourceName(event.files);
        }
        if (event.nativeHint)
        {
            if (!directory.empty())
            {
                *event.nativeHint = dropInstruction(event, m_desktopSourceName) + dropTargetName(directory);
            }
            return;
        }
        const bool start = m_desktopHint.empty();
        m_desktopHint = dropHint(event, m_desktopSourceName, directory);
        m_hintPosition = event.position;
        if (event.image.empty())
        {
            m_hintPosition.y += form().scaler().scale(24.0f);
        }
        else if (start || Tooltip::control() != this)
        {
            form().tooltip().showDragPreview(*this, event.image, event.hotspot.toFloat());
            return;
        }
        form().tooltip().showRightNow(*this);
    }

    bool DocumentsBrowserBase::canDropMove(const FileDragEvent& event, const Path& directory) const
    {
        return event.canMove && std::ranges::none_of(event.files, [&](const Path& source) {
            return !canMoveFrom(source) || sameDirectory(source.parent_path(), directory);
        });
    }

    const DocumentsFolder* DocumentsBrowserBase::storageForPath(const Path& location) const
    {
        const DocumentsFolder* root{};
        for (const StorageEntry& entry : m_storages)
        {
            if (entry.folder->available() && FileOperations::containsPath(entry.folder->directory(), location)
                && (!root || FileOperations::containsPath(root->directory(), entry.folder->directory())))
            {
                root = entry.folder.get();
            }
        }
        return root;
    }

    std::wstring DocumentsBrowserBase::dragSourceName(const FilePaths& files)
    {
        if (files.size() == 1)
        {
            return storageName(files.front());
        }
        bool folders = false;
        bool documents = false;
        for (const Path& file : files)
        {
            std::error_code error;
            if (std::filesystem::is_directory(file, error))
            {
                folders = true;
            }
            else
            {
                documents = true;
            }
            if (error || (folders && documents))
            {
                return std::to_wstring(files.size()) + L" items";
            }
        }
        return std::to_wstring(files.size()) + (folders ? L" folders" : L" files");
    }

    std::wstring DocumentsBrowserBase::dropInstruction(const FileDragEvent& event, const std::wstring_view source)
    {
        if (event.ask)
        {
            return L"Paste options in ";
        }
        std::wstring text = event.action == FileDropAction::Move ? L"Move " : L"Copy ";
        if (!source.empty())
        {
            text += source;
            text += L" ";
        }
        return text + L"to ";
    }

    Text DocumentsBrowserBase::dropHint(const FileDragEvent& event, const std::wstring_view source,
        const Path& directory)
    {
        if (directory.empty())
        {
            return Text{ InTextIcon{ Icons::RowIcons::Size, Icons::ErrorIcon::draw } };
        }
        const auto icon = event.ask ? Icons::PasteIcon::draw
            : event.action == FileDropAction::Move ? Icons::RowIcons::drawMoveInto : Icons::CopyIcon::draw;
        Text text{ InTextIcon{ Icons::RowIcons::Size, icon }, Space{ Icons::RowIcons::Gap } };
        text << dropInstruction(event, source) << appContext().fileLink(directory, dropTargetName(directory));
        return text;
    }

    std::wstring DocumentsBrowserBase::dropTargetName(const Path& directory) const
    {
        const DocumentsFolder* storage = storageForPath(directory);
        return storage && storage->directory() == directory ? storage->name() : storageName(directory);
    }

    void DocumentsBrowserBase::finishDrop(FileDragEvent& event, const Path& directory)
    {
        FileDropAction action = std::exchange(event.action, FileDropAction::None);
        if (event.files.empty() || action == FileDropAction::None)
        {
            setDropTarget(nullptr);
            return;
        }
        if (event.ask)
        {
            m_expandTimer.stop();
            Menu menu{ *this };
            const Text source = documentInQuestionText(dragSourceName(event.files));
            const Text target = documentInQuestionText(dropTargetName(directory));
            const FileDropAction preferred = std::exchange(action, FileDropAction::None);
            const auto add = [&](const FileDropAction choice) {
                const bool move = choice == FileDropAction::Move;
                if (move ? !canDropMove(event, directory) : !event.canCopy)
                {
                    return;
                }
                MenuItem& item = menu.add(
                    Button::OnDrawIcon{ move ? Icons::RowIcons::drawMoveInto : Icons::CopyIcon::draw },
                    Text{ move ? L"Move " : L"Copy ", source, L" to ", target },
                    WordWrap::Yes,
                    MenuItem::OnClick{ [&action, choice](ClickEvent&) {
                        action = choice;
                    } }
                );
                if (choice == preferred)
                {
                    menu.focusOnShow(item);
                }
            };
            add(preferred);
            add(preferred == FileDropAction::Copy ? FileDropAction::Move : FileDropAction::Copy);
            menu.addSeparator();
            menu.add(L"Cancel", MenuItem::OnClick{ [](ClickEvent&) {} });
            menu.execute();
        }
        setDropTarget(nullptr);
        if (action == FileDropAction::None || (!event.local && action == FileDropAction::Move
            && !confirmExternalMove(*this, event.files, directory)))
        {
            return;
        }
        const DocumentTransfer transfer = action == FileDropAction::Move
            ? DocumentTransfer::Move : DocumentTransfer::Copy;
        if (transferItems(*this, event.files, directory, transfer).size() == event.files.size())
        {
            event.action = action;
        }
    }

    Path DocumentsBrowserBase::dropFolder(Control* hit, FileDragEvent& event, const bool desktop)
    {
        event.action = FileDropAction::None;
        const KeyModifiers keys = event.modifiers;
        const FilePaths& sources = event.files;
        const auto reject = [this]() {
            setDropTarget(nullptr);
            return Path{};
        };
        if (!hit || !currentPage() || (sources.empty() && !desktop))
        {
            return reject();
        }
        Control* target{};
        const PageData* page{};
        if (m_tree->containsNested(hit))
        {
            const std::wstring path = m_tree->rowPath(hit, target);
            page = path.empty() ? nullptr : findPageData(path);
        }
        else if (crumbs().containsNested(hit))
        {
            const ControlSpanC parts = childrenOf(crumbs());
            const PageData* ancestor = &currentPage()->pageData();
            for (const auto& part : std::views::reverse(parts))
            {
                if (part->containsNested(hit))
                {
                    page = ancestor;
                    target = part.get();
                    break;
                }
                ancestor = ancestor ? ancestor->parent : nullptr;
            }
        }
        else
        {
            for (BrowserTab& tab : tabs())
            {
                if (tab.containsNested(hit))
                {
                    target = &tab;
                    page = tab.pageData();
                    break;
                }
            }
        }
        Path path;
        if (page && isFolderPage(*page))
        {
            path = storageFolder(*page).directory();
        }
        else if (currentPage()->tag().value == k_homePageTag)
        {
            auto& list = static_cast<DocumentsHomePageBase&>(*currentPage());
            for (DocumentTile* tile : list.m_tiles->tiles())
            {
                if ((tile->isSubfolder() || tile->storage()) && tile->containsNested(hit))
                {
                    target = tile;
                    path = tile->storage() ? tile->storage()->directory() : tile->path();
                    break;
                }
            }
            if (!target && (desktop || event.ask || keys.ctrl) && !list.m_storageTiles
                && list.m_tiles->view().parent()->containsNested(hit))
            {
                target = list.m_tiles->view().parent();
                path = list.storageFolder().directory();
            }
        }
        if (path.empty() || std::ranges::any_of(sources, [&](const Path& source) {
            return FileOperations::containsPath(source, path);
        }))
        {
            return reject();
        }
        std::error_code error;
        if (!writableFolder(path, error))
        {
            return reject();
        }
        // Alt and Ctrl+Shift request a link, which the document browser cannot create.
        if (!event.ask && (keys.alt || (keys.ctrl && keys.shift)))
        {
            return reject();
        }
        const bool sameStorage = event.local && !sources.empty()
            && storageForPath(sources.front().parent_path()) == storageForPath(path);
        const bool canMove = canDropMove(event, path);
        bool move = !keys.ctrl && (keys.shift || (sameStorage && event.canMove) || !event.canCopy);
        if (event.ask)
        {
            move = canMove && (move || !event.canCopy);
        }
        if (move ? !canMove : !event.canCopy)
        {
            return reject();
        }
        setDropTarget(target);
        event.action = move ? FileDropAction::Move : FileDropAction::Copy;
        return path;
    }

    void DocumentsBrowserBase::setFileClipboard(FilePaths paths, const bool cut, const InputStamp stamp)
    {
        Transfer::Source source;
        if (!paths.empty())
        {
            source.add<Transfer::FileList>({ paths, cut });
        }
        Transfer::Clipboard& clipboard = formContext().clipboard();
        clipboard.set(std::move(source), stamp);
        m_cutGeneration = clipboard.generation();
        m_cutFiles = cut && clipboard.accepts({ Transfer::FileList::format() }) ? std::move(paths) : FilePaths{};
        refreshCutItems();
        StdActions::paste.invalidateState();
    }

    void DocumentsBrowserBase::refreshCutItems()
    {
        for (BrowserTab& tab : tabs())
        {
            if (tab.page() && tab.page()->tag().value == k_homePageTag)
            {
                static_cast<DocumentsHomePageBase&>(*tab.page()).refreshCutItems();
            }
        }
    }

    bool DocumentsBrowserBase::confirmExternalMove(Control& owner, const FilePaths& files, const Path& directory)
    {
        Text message{ L"Move " };
        const bool single = files.size() == 1;
        const std::wstring source = dragSourceName(files);
        message << (single ? appContext().fileLink(files.front(), source) : Text{ source });
        message << L" to " << appContext().fileLink(directory, dropTargetName(directory))
            << (single ? L" and remove the original?" : L" and remove the originals?");
        MessageDialog confirm{ owner, L"Move files", std::move(message) };
        confirm.setPlacement(FormPlacement::Center, owner.form().geometry());
        confirm.add(DialogAnswer::Yes);
        confirm.add(DialogAnswer::Cancel);
        return confirm.execute() == DialogAnswer::Yes;
    }

    void DocumentsBrowserBase::pasteFiles(Control& owner, const Path& directory, const InputStamp stamp)
    {
        Transfer::Clipboard& clipboard = formContext().clipboard();
        const std::uint64_t generation = clipboard.generation();
        Transfer::Offer* offer = clipboard.offer();
        if (!offer)
        {
            return;
        }
        std::optional<Transfer::FileSelection> files = Transfer::take<Transfer::FileList>(*offer);
        if (!files)
        {
            Text message = Icons::messageText(MessageIcon::Error,
                L"Could not read the file list from the clipboard.");
            if (offer->readError())
            {
                message << L" " << errorDescription(offer->readError());
            }
            ContextMessage::show(*this, std::move(message));
            return;
        }
        if (files->cut && (generation != m_cutGeneration || m_cutFiles.empty())
            && !confirmExternalMove(owner, files->paths, directory))
        {
            return;
        }
        const FilePaths done = transferItems(owner, files->paths, directory,
            files->cut ? DocumentTransfer::Move : DocumentTransfer::Copy);
        if (files->cut && !done.empty() && clipboard.generation() == generation)
        {
            std::erase_if(files->paths, [&](const Path& path) {
                return std::ranges::find(done, path) != done.end();
            });
            setFileClipboard(std::move(files->paths), true, stamp);
        }
    }

    PageData* DocumentsBrowserBase::folderPage(const DocumentsFolder& folder)
    {
        for (const StorageEntry& entry : m_storages)
        {
            if (entry.folder.get() == &folder)
            {
                return findPageData(pagePathOfDocument(entry.id));
            }
            const Path relative = folder.directory().lexically_relative(entry.folder->directory());
            const auto child = entry.subfolders.find(relative);
            if (child != entry.subfolders.end() && child->second.get() == &folder)
            {
                return findPageData(documentPath(*entry.folder, relative.generic_wstring()));
            }
        }
        return nullptr;
    }

    Path DocumentsBrowserBase::chooseDestination(Control& owner, DocumentsFolder& from,
        const DocumentTransfer transfer)
    {
        const bool move = transfer == DocumentTransfer::Move;
        PropertiesDialog dialog{ owner, move ? L"Move to folder" : L"Copy to folder", move ? L"Move" : L"Copy" };
        dialog.setPreferredSize({ 420.0f, 440.0f });
        dialog.setMinSize({ 320.0f, 260.0f });
        dialog.setUserResizable(true);
        DocumentsFolder* selected = from.canWrite() ? &from : nullptr;
        Path result;
        Button& create = dialog.fields().createBottomBar<Button>(L"New folder");
        FolderSidebar& scroll = dialog.fields().createBody<FolderSidebar>(ScrollBars::Both);
        FolderTree& tree = scroll.createBody<FolderTree>(*this, [&](const std::wstring& path) {
            PageData* page = path.empty() ? nullptr : findPageData(path);
            selected = page ? &storageFolder(*page) : nullptr;
            create.invalidateState();
            dialog.acceptButton().invalidateState();
        });
        const auto enabled = [&selected](GetStateEvent& event) {
            event.state.enabled = selected && selected->canWrite();
            event.stopPropagation();
        };
        create.onGetState(enabled);
        dialog.acceptButton().onGetState(enabled);
        dialog.acceptButton().onClick([&](ClickEvent& event) {
            if (selected && selected->canWrite())
            {
                result = selected->directory();
                event.closeForm();
            }
        });
        create.onClick([&](ClickEvent&) {
            if (!selected || !selected->canWrite())
            {
                return;
            }
            PromptDialog prompt{ create, L"New folder", L"New folder" };
            prompt.onAccept([&](AcceptEditEvent& event) {
                const Path target = selected->fileOf(event.text.plainText());
                std::error_code error;
                if (target.empty() || !writableFolder(selected->directory(), error))
                {
                    event.refuse(L"Choose a writable folder and enter a folder name.");
                    return;
                }
                selected->needDirectory();
                if (!std::filesystem::create_directory(target, error))
                {
                    event.refuse(error ? L"Could not create the folder. " + errorDescription(error)
                        : L"An item with that name already exists.");
                    return;
                }
                selected->refresh();
                PageData* child = findPageData(documentPath(*selected, target.filename().wstring()));
                selected = &storageFolder(*child);
                tree.follow(child);
            });
            prompt.execute();
        });
        PageData* start = selected ? folderPage(from) : nullptr;
        tree.follow(start);
        dialog.execute();
        return result;
    }

    FilePaths DocumentsBrowserBase::transferItems(Control& owner, const FilePaths& sources,
        const Path& directory, const DocumentTransfer transfer)
    {
        const bool move = transfer == DocumentTransfer::Move;
        std::error_code error;
        DocumentsFolder* destination = writableFolder(directory, error);
        if (!destination)
        {
            Text message = Icons::messageText(MessageIcon::Error, L"Cannot use ");
            message << appContext().fileLink(directory, storageName(directory))
                << L". Choose a folder in a writable storage.";
            if (error)
            {
                message << L" " << errorDescription(error);
            }
            ContextMessage::show(*this, std::move(message));
            return {};
        }
        const auto containsStorage = [this](const Path& path) {
            return std::ranges::any_of(m_storages, [&](const StorageEntry& entry) {
                return entry.folder->available() && FileOperations::containsPath(path, entry.folder->directory());
            });
        };
        Text failures;
        const auto report = [&](const Path& path, const std::wstring_view reason) {
            if (!failures.empty())
            {
                failures << k_endLine;
            }
            failures << Icons::messageText(MessageIcon::Error, move ? L"Could not move " : L"Could not copy ")
                << appContext().fileLink(path, storageName(path)) << L". " << reason;
        };
        TransferItems items;
        std::map<std::pair<bool, bool>, Conflict> choices;
        PageData* parent = folderPage(*destination);
        if (!parent)
        {
            ContextMessage::show(*this, Icons::messageText(MessageIcon::Error,
                L"The destination storage is unavailable."));
            return {};
        }
        FilePaths completed;
        for (const Path& source : sources)
        {
            const std::filesystem::file_status status = std::filesystem::symlink_status(source, error);
            if (error)
            {
                report(source, errorDescription(error));
                continue;
            }
            const bool folder = std::filesystem::is_directory(status);
            const std::wstring name = source.filename().wstring();
            Path target = destination->fileOf(name);
            if (target.empty() || !source.is_absolute() || source != source.lexically_normal()
                || (!folder && (!std::filesystem::is_regular_file(status)
                    || source.extension() != m_folder.kind().extension)))
            {
                report(source, L"Choose a folder or a document of this application's file type.");
                continue;
            }
            if (folder && FileOperations::containsPath(source, directory))
            {
                report(source, L"The destination is inside the source folder.");
                continue;
            }
            if (std::ranges::any_of(sources, [&](const Path& other) {
                return &other != &source && FileOperations::containsPath(other, source);
            }))
            {
                report(source, L"The selection includes this item more than once.");
                continue;
            }
            if (move && (containsStorage(source) || requiresReadOnly(source)))
            {
                report(source, L"The item is read-only or contains a registered storage.");
                continue;
            }
            const bool sameFolder = sameDirectory(source.parent_path(), directory);
            if (move && sameFolder)
            {
                completed.push_back(source);
                continue;
            }
            const auto planned = [&](const Path& path) {
                return std::ranges::any_of(items, [&](const TransferItem& item) {
                    return item.target == path;
                });
            };
            const std::filesystem::file_status existing = std::filesystem::symlink_status(target, error);
            if (error && error != std::errc::no_such_file_or_directory)
            {
                report(target, errorDescription(error));
                continue;
            }
            error.clear();
            bool replace = false;
            bool number = sameFolder;
            if (!number && (std::filesystem::exists(existing) || planned(target)))
            {
                PageData* previous = parent->findSubItem(name);
                const bool canReplace = !planned(target) && existing.type() == status.type()
                    && !containsStorage(target) && !requiresReadOnly(target) && !openAt(target)
                    && (!previous || !isPageInUse(*previous))
                    && std::ranges::none_of(sources, [&](const Path& path) {
                        return FileOperations::containsPath(target, path);
                    });
                const std::pair key{ folder, canReplace };
                bool applyToAll = false;
                Conflict choice;
                if (const auto found = choices.find(key); found != choices.end())
                {
                    choice = found->second;
                }
                else
                {
                    Text message = appContext().fileLink(directory, destination->name());
                    if (std::filesystem::exists(existing))
                    {
                        message << L" already contains " << appContext().fileLink(target, name) << L".";
                    }
                    else
                    {
                        message << L" would receive two items named " << documentInQuestionText(name) << L".";
                    }
                    choice = resolveConflict(owner, std::move(message), folder, canReplace, applyToAll);
                }
                if (choice == Conflict::Cancel)
                {
                    return {};
                }
                if (applyToAll)
                {
                    choices[key] = choice;
                }
                if (choice == Conflict::Skip)
                {
                    continue;
                }
                number = choice == Conflict::KeepBoth;
                replace = choice == Conflict::Replace;
            }
            if (number)
            {
                target = FileOperations::numberedPath(target, folder, error);
                while (!error && planned(target))
                {
                    target = FileOperations::numberedPath(target, folder, error);
                }
                if (error)
                {
                    report(source, errorDescription(error));
                    continue;
                }
            }
            PageData* previous = parent->findSubItem(target.filename().wstring());
            if ((previous && isPageInUse(*previous)) || containsStorage(target) || requiresReadOnly(target)
                || openAt(target))
            {
                report(target, L"The destination is open or protected.");
                continue;
            }
            PageData* page{};
            if (move)
            {
                bool blocked = false;
                for (const StorageEntry& entry : m_storages)
                {
                    const Path& root = entry.folder->directory();
                    if (!entry.folder->available() || !FileOperations::containsPath(root, source))
                    {
                        continue;
                    }
                    const Path relative = source.lexically_relative(root);
                    const std::wstring address = documentPath(*entry.folder, relative.generic_wstring());
                    if (entry.folder->readOnly() || address.empty())
                    {
                        report(source, L"The source storage is read-only or the address is invalid.");
                        blocked = true;
                        break;
                    }
                    PageData* candidate = findPageData(address);
                    if (candidate && isPageInUse(*candidate) && page && isPageInUse(*page))
                    {
                        report(source, L"Close the tabs for this item in one of the overlapping storages.");
                        blocked = true;
                        break;
                    }
                    if (candidate && (!page || isPageInUse(*candidate)))
                    {
                        page = candidate;
                    }
                }
                if (blocked)
                {
                    continue;
                }
            }
            items.push_back({ source, target, replace, page });
        }
        FilePaths targets;
        if (!items.empty())
        {
            if (!std::filesystem::exists(directory, error) && !error)
            {
                destination->needDirectory();
            }
            runTransfer(owner, items, move);
            for (const TransferItem& item : items)
            {
                if (item.result.published)
                {
                    targets.push_back(item.target);
                }
                if (item.result.moved && item.page)
                {
                    followMove(item.source, item.target, *destination, *item.page, *parent);
                }
                if (item.result.error && item.result.error != std::errc::operation_canceled)
                {
                    if (item.result.published)
                    {
                        if (!failures.empty())
                        {
                            failures << k_endLine;
                        }
                        const Path& failed = item.result.failedPath;
                        failures << Icons::messageText(MessageIcon::Error, L"Saved ")
                            << appContext().fileLink(item.target, storageName(item.target))
                            << L" but could not finish cleanup at " << appContext().fileLink(failed, storageName(failed))
                            << L". " << errorDescription(item.result.error);
                    }
                    else
                    {
                        report(item.result.failedPath, errorDescription(item.result.error));
                    }
                }
                if (move ? item.result.moved : item.result.published)
                {
                    completed.push_back(item.source);
                }
            }
            refreshFolders();
            selectTransferred(*destination, targets);
        }
        if (!failures.empty())
        {
            ContextMessage::show(*this, std::move(failures));
        }
        return completed;
    }

    void DocumentsBrowserBase::followMove(const Path& source, const Path& target,
        DocumentsFolder& destination, PageData& sourcePage, PageData& parent)
    {
        const std::wstring name = target.filename().wstring();
        if (PageData* previous = parent.findSubItem(name))
        {
            std::erase_if(parent.items, [previous](const PageDataPtr& item) {
                return item.get() == previous;
            });
        }
        m_tree->disconnect();
        const PageData* sourceRoot = &sourcePage;
        while (sourceRoot->parent && sourceRoot->parent->parent)
        {
            sourceRoot = sourceRoot->parent;
        }
        Subfolders moved;
        for (const StorageEntry& entry : m_storages)
        {
            if (entry.id != sourceRoot->name)
            {
                continue;
            }
            for (auto item = entry.subfolders.begin(); item != entry.subfolders.end(); )
            {
                const Path& directory = item->second->directory();
                if (FileOperations::containsPath(source, directory))
                {
                    const Path next = directory == source ? target : target / directory.lexically_relative(source);
                    static_cast<BrowserStorage&>(*item->second).relocate(next);
                    moved.emplace(next, std::move(item->second));
                    item = entry.subfolders.erase(item);
                }
                else
                {
                    ++item;
                }
            }
        }
        for (const StorageEntry& entry : m_storages)
        {
            const Path& root = entry.folder->directory();
            const auto found = entry.subfolders.find(destination.directory().lexically_relative(root));
            if (entry.folder.get() != &destination
                && (found == entry.subfolders.end() || found->second.get() != &destination))
            {
                continue;
            }
            for (auto& [path, folder] : moved)
            {
                entry.subfolders.insert_or_assign(path.lexically_relative(root), std::move(folder));
            }
            break;
        }
        if (isDocumentPage(sourcePage))
        {
            for (BrowserTab& tab : tabs())
            {
                if (tab.pageData() == &sourcePage && tab.page() && tab.page()->tag().value == k_documentPageTag)
                {
                    static_cast<DocumentPage&>(*tab.page()).m_storage = { &destination, false };
                }
            }
        }
        renamePageData(sourcePage, name, &parent);
    }

    void DocumentsBrowserBase::selectTransferred(DocumentsFolder& destination, const FilePaths& targets)
    {
        if (targets.empty())
        {
            return;
        }
        m_transferSelection = targets;
        for (BrowserTab& tab : tabs())
        {
            if (!tab.page() || tab.page()->tag().value != k_homePageTag)
            {
                continue;
            }
            auto& page = static_cast<DocumentsHomePageBase&>(*tab.page());
            if (page.m_storageTiles || page.storageFolder().directory() != destination.directory())
            {
                continue;
            }
            page.selectFiles(targets);
            m_transferSelection.clear();
        }
    }

    void DocumentsBrowserBase::createExplorer(Dom::Section& config)
    {
        ScrollBox& sidebar = createLeftBar<FolderSidebar>(
            Elements::Page, ScrollBars::Both, MinSize{ 100.0f, 0.0f }, PreferredSize{ k_defaultWidth, 0.0f }
        );
        m_tree = &sidebar.createBody<FolderTree>(*this);
        pageControl().setMinSize(MinSize{ 300.0f, 0.0f });
        createSplitter(PanelSlot::Left);
        if (config.child(k_sidebarWidth))
        {
            const float width = (config / k_sidebarWidth).get<float>();
            setBarExtent(PanelSlot::Left, std::isfinite(width) && width > 0.0f ? width : k_defaultWidth);
            onBarResize([&config](BarResizeEvent& event) {
                if (event.slot == PanelSlot::Left)
                {
                    (config / k_sidebarWidth).set(event.extent);
                }
            });
            m_showFolderTree = (config / k_sidebarVisible).get<bool>();
        }

        ToolButton& folders = navigationBar().add<ToolButton>(
            IconSize{ 18.0f }, ButtonViewMode::IconOnly, Button::OnDrawIcon{ drawStorageIcon },
            MouseFocus::Keep, L"Folders", TooltipText{ L"Show or hide the folder tree" }
        );
        m_foldersButton = &folders;
        folders.onGetState([this](GetStateEvent& event) {
            event.state.selected = m_showFolderTree;
            event.stopPropagation();
        });
        folders.onClick([this, &config, &sidebar, &folders](ClickEvent&) {
            m_showFolderTree = !m_showFolderTree;
            sidebar.setVisible(m_showFolderTree);
            if (config.child(k_sidebarVisible))
            {
                (config / k_sidebarVisible).set(m_showFolderTree);
            }
            folders.invalidateState();
            m_tree->rebuild();
        });
        ToolButton& refresh = navigationBar().add<ToolButton>(
            IconSize{ 18.0f }, ButtonViewMode::IconOnly, Button::OnDrawIcon{ Icons::RefreshIcon::draw },
            MouseFocus::Keep, L"Refresh", TooltipText{ L"Refresh the folders and file list (F5)" }
        );
        refresh.onClick([this](ClickEvent&) {
            refreshFolders();
        });
        ToolButton& address = navigationBar().add<ToolButton>(
            IconSize{ 18.0f }, ButtonViewMode::IconOnly, Button::OnDrawIcon{ Icons::RenameIcon::draw },
            MouseFocus::Keep, L"Address", TooltipText{ L"Edit or copy the address (Ctrl+L)" }
        );
        address.onClick([this](ClickEvent&) {
            editAddress();
        });
        m_address = &addressBar().add<PromptBox>(
            Elements::Section, Padding{ 8.0f, 4.0f }, Border{ Thickness::Thin }, WordWrap::No
        );
        crumbs().onClick([this](ClickEvent&) {
            editAddress();
        });
        m_focusChanged = form().onFocusChange([this](FormFocusChangeEvent&) {
            if (m_address->visible() && !m_address->isFocused())
            {
                closeAddress();
            }
        });
    }

    void DocumentsBrowserBase::editAddress()
    {
        BrowserPage* page = currentPage();
        if (!page)
        {
            return;
        }
        const Url url = page->tab().url();
        m_address->setRefusal({});
        m_address->text() = Text{ url.str().empty() ? L"/" : url.str() };
        addressBar().setCurrentItem(*m_address);
        m_address->setFocus();
        m_address->selectAll();
        m_address->invalidateFormAlign();
    }

    void DocumentsBrowserBase::closeAddress()
    {
        addressBar().setCurrentItem(crumbs());
    }

    void DocumentsBrowserBase::openAddress()
    {
        const std::optional<Url> url = resolveAddress(m_address->text().plainText());
        if (!url)
        {
            m_address->setRefusal(L"Enter an existing folder or document in a registered storage.");
            m_address->showRefusal();
            return;
        }
        closeAddress();
        FocusNavigator{ form() }.enterShown(pageControl());
        goToLater(*url);
    }

    void DocumentsBrowserBase::refreshFolders()
    {
        for (const StorageEntry& entry : m_storages)
        {
            entry.folder->refresh();
            for (const auto& [relative, child] : entry.subfolders)
            {
                child->refresh();
            }
        }
        m_tree->rebuild();
    }

    DocumentsFolder* DocumentsBrowserBase::folderAt(const StorageEntry& entry,
        const std::filesystem::path& relative, std::error_code& error) const
    {
        if (relative.empty())
        {
            return entry.folder.get();
        }
        const std::filesystem::path directory = entry.folder->subdirectory(relative, error);
        if (directory.empty())
        {
            return nullptr;
        }
        std::unique_ptr<DocumentsFolder>& child = entry.subfolders[relative];
        if (!child)
        {
            child = std::make_unique<BrowserStorage>(m_folder, directory,
                requiresReadOnly(directory));
        }
        return child.get();
    }

    bool DocumentsBrowserBase::canChangeFolder(const DocumentsFolder& parent,
        const std::filesystem::path& path) const
    {
        if (!parent.canChangeFolder(path) || requiresReadOnly(path))
        {
            return false;
        }
        return std::ranges::none_of(m_storages, [&path](const StorageEntry& entry) {
            return entry.folder->available() && atOrBelow(entry.folder->directory(), path);
        });
    }

    std::wstring DocumentsBrowserBase::renameSubfolder(PageData& data, AcceptEditEvent& event)
    {
        DocumentsFolder& parent = storageFolder(*data.parent);
        const std::filesystem::path path = parent.fileOf(data.name);
        if (!canChangeFolder(parent, path))
        {
            event.refuse(L"This folder cannot be renamed.");
            return {};
        }
        const std::filesystem::path target = parent.fileOf(event.text.plainText());
        for (const StorageEntry& entry : m_storages)
        {
            for (const auto& [relative, folder] : entry.subfolders)
            {
                if (atOrBelow(folder->directory(), target) && target != path
                    && std::ranges::any_of(folder->listeners(), [this](const auto* listener) {
                        return listener != m_tree;
                    }))
                {
                    event.refuse(L"Close the tabs at that address before reusing its name.");
                    return {};
                }
            }
        }
        const std::wstring name = parent.renameFolder(path, event);
        if (name.empty())
        {
            return {};
        }
        // The next path change reconnects the tree. Release its references before replacing
        // cached folders from an earlier visit to the destination.
        m_tree->disconnect();
        for (const StorageEntry& entry : m_storages)
        {
            std::erase_if(entry.subfolders, [&target](const auto& item) {
                return atOrBelow(item.second->directory(), target);
            });
            Subfolders moved;
            for (auto item = entry.subfolders.begin(); item != entry.subfolders.end(); )
            {
                const std::filesystem::path& directory = item->second->directory();
                if (!atOrBelow(directory, path))
                {
                    ++item;
                    continue;
                }
                const std::filesystem::path next = directory == path ? target
                    : target / directory.lexically_relative(path);
                static_cast<BrowserStorage&>(*item->second).relocate(next);
                moved.emplace(next.lexically_relative(entry.folder->directory()), std::move(item->second));
                item = entry.subfolders.erase(item);
            }
            entry.subfolders.merge(moved);
        }
        return name;
    }

    bool DocumentsBrowserBase::deleteSubfolder(DocumentsFolder& parent, const std::filesystem::path& path,
        std::error_code& error, std::wstring& nativeMessage)
    {
        if (!canChangeFolder(parent, path))
        {
            error = std::make_error_code(std::errc::operation_not_permitted);
            return false;
        }
        for (const BrowserTab& tab : tabs())
        {
            if (tab.pageData() && atOrBelow(storageFolder(*tab.pageData()).directory(), path))
            {
                error = std::make_error_code(std::errc::device_or_resource_busy);
                return false;
            }
        }
        return FileOperations::moveToTrash(path, error, &nativeMessage);
    }

    void DocumentsBrowserBase::showFolderProperties(Control& owner, const DocumentsFolder& parent,
        const std::filesystem::path& path)
    {
        PropertiesDialog dialog{ owner, L"Folder properties", L"Close", true };
        StackPanel& fields = dialog.fields().createBody<StackPanel>(
            Orientation::Vertical, Spacing{ 8.0f }, MinSize{ 340.0f, 0.0f }, MaxSize{ 540.0f, k_maxFloat }
        );
        addFileProperty(fields, L"Folder", appContext().fileLink(path));
        addFileProperty(fields, L"Access", Text{ parent.readOnly() || requiresReadOnly(path)
            ? L"Read-only" : L"Read-write" });
        std::error_code error;
        const std::filesystem::file_time_type modified = std::filesystem::last_write_time(path, error);
        if (error)
        {
            addFileProperty(fields, L"Status",
                Text{ Icons::messageText(MessageIcon::Error, L"Could not read the modification time. "),
                    errorDescription(error) });
        }
        else
        {
            addFileProperty(fields, L"Modified", Text{
                std::format(L"{:%F %T} UTC", std::chrono::floor<std::chrono::seconds>(modified))
            });
        }
        dialog.execute();
    }

    DocumentListViewMode DocumentsBrowserBase::savedListViewMode(const bool storages) const
    {
        const Dom::DomNodeBase* node = settings().appConfig().child(
            storages ? k_storageListMode : k_fileListMode);
        if (node)
        {
            const std::wstring value = node->get<std::wstring>();
            for (const DocumentListViewMode mode : k_documentListViewModes)
            {
                if (listViewModeName(mode) == value)
                {
                    return mode;
                }
            }
        }
        return k_defaultDocumentListViewMode;
    }

    void DocumentsBrowserBase::saveListViewMode(const bool storages, const DocumentListViewMode mode)
    {
        Dom::DomNodeBase* node = settings().appConfig().child(
            storages ? k_storageListMode : k_fileListMode);
        if (node && savedListViewMode(storages) != mode)
        {
            node->set(listViewModeName(mode));
        }
    }

    bool DocumentsBrowserBase::isStoragePage(const PageData& data)
    {
        return data.parent && isHomePage(*data.parent) && isStorageId(data.name);
    }

    const DocumentsBrowserBase::StorageEntry* DocumentsBrowserBase::storageEntry(
        const std::wstring_view id) const
    {
        const StorageEntries::const_iterator entry =
            std::ranges::find(m_storages, id, &StorageEntry::id);
        return entry == m_storages.end() ? nullptr : &*entry;
    }

    const StorageDefault* DocumentsBrowserBase::storageDefault(const std::filesystem::path& path) const
    {
        if (!path.is_absolute())
        {
            return nullptr;
        }
        for (const StorageDefault& storage : m_folder.defaultStorages())
        {
            if (sameDirectory(storage.location, path))
            {
                return &storage;
            }
        }
        return nullptr;
    }

    bool DocumentsBrowserBase::requiresReadOnly(const std::filesystem::path& path,
        const DocumentsFolder* editing) const
    {
        if (m_folder.readOnly()
            && (atOrBelow(path, m_folder.directory()) || sameDirectory(m_folder.directory(), path)))
        {
            return true;
        }
        for (const StorageDefault& preset : m_folder.defaultStorages())
        {
            if (preset.readOnly && (atOrBelow(path, preset.location) || sameDirectory(preset.location, path)))
            {
                return true;
            }
        }
        return std::ranges::any_of(m_storages, [&path, editing](const StorageEntry& entry) {
            return entry.userReadOnly && entry.folder->available() && entry.folder.get() != editing
                && atOrBelow(path, entry.folder->directory());
        });
    }

    std::unique_ptr<DocumentsFolder> DocumentsBrowserBase::makeStorage(
        const std::filesystem::path& path, const bool readOnly, const std::wstring_view name) const
    {
        const StorageDefault* preset = storageDefault(path);
        auto storage = std::make_unique<BrowserStorage>(m_folder, path, readOnly || requiresReadOnly(path));
        storage->setName(name.empty() && preset ? std::wstring_view{ preset->name } : name);
        return storage;
    }

    DocumentsBrowserBase::StorageEntry& DocumentsBrowserBase::addStorage(BrowserSettings& settings,
        const std::filesystem::path& path, const bool readOnly, const std::wstring_view name)
    {
        std::size_t number = 0;
        std::wstring id{};
        do
        {
            id.assign(k_storagePrefix).append(std::to_wstring(++number));
        }
        while (storageEntry(id) || homePageData().findSubItem(id) || savedTabsUseStorage(settings, id));
        return m_storages.emplace_back(StorageEntry{
            .id = std::move(id),
            .folder = makeStorage(path, readOnly, name),
            .userReadOnly = readOnly
        });
    }

    void DocumentsBrowserBase::storeStorages(Dom::Section& config) const
    {
        Dom::DomNodeBase* stored = config.child(k_storages);
        if (!stored)
        {
            return;
        }
        const DocumentsFolder& primary = *m_storages.front().folder;
        (config / k_primaryRemoved).set(!primary.available());
        (config / k_primaryReadOnly).set(m_storages.front().userReadOnly);
        (config / k_primaryName).set(primary.customName());
        StorageSettings& entries = stored->as<StorageSettings>();
        entries.clear();
        for (const StorageEntry& entry : m_storages)
        {
            const StorageDefault* preset = storageDefault(entry.folder->directory());
            const bool fromDefaults = entry.fromDefaults || (preset && !entry.folder->available());
            if (entry.id == k_primaryStorageId || (!fromDefaults && !entry.folder->available()))
            {
                continue;
            }
            Dom::Section& storedEntry = entries.add();
            (storedEntry / ConfigNames::Id).set(entry.id);
            if (!preset || entry.folder->customName() != preset->name)
            {
                (storedEntry / k_name).set(entry.folder->customName());
            }
            (storedEntry / k_location).set(entry.folder->directory().wstring());
            (storedEntry / k_readOnly).set(entry.userReadOnly);
            (storedEntry / k_fromDefaults).set(fromDefaults);
            (storedEntry / k_removed).set(!entry.folder->available() && !entry.inactiveDefault);
        }
    }

    void DocumentsBrowserBase::collectStorageTiles()
    {
        m_storageTiles.clear();
        for (const StorageEntry& entry : m_storages)
        {
            if (entry.folder->available() && !entry.folder->directory().empty())
            {
                m_storageTiles.push_back({ entry.folder.get(), entry.id });
            }
        }
    }

    void DocumentsBrowserBase::refreshStoragePages()
    {
        for (BrowserTab& tab : tabs())
        {
            if (tab.page() && tab.page()->tag().value == k_homePageTag)
            {
                auto& page = static_cast<DocumentsHomePageBase&>(*tab.page());
                page.rebuildStorageTiles(&page == currentPage() ? m_storageToSelect : L"");
            }
        }
        m_tree->rebuild();
        m_storageToSelect.clear();
        StdActions::save.invalidateState();
        StdActions::saveAs.invalidateState();
        StdActions::rename.invalidateState();
        StdActions::del.invalidateState();
    }

    void DocumentsBrowserBase::updateStorageAccess()
    {
        for (const StorageEntry& entry : m_storages)
        {
            entry.folder->setReadOnly(entry.userReadOnly || requiresReadOnly(entry.folder->directory()));
            for (const auto& [relative, folder] : entry.subfolders)
            {
                if (!entry.folder->available())
                {
                    folder->detach();
                }
                else
                {
                    folder->setReadOnly(requiresReadOnly(folder->directory()));
                }
            }
        }
    }

    void DocumentsBrowserBase::storageChanged(const std::wstring_view selection)
    {
        updateStorageAccess();
        collectStorageTiles();
        storeStorages(settings().appConfig());
        m_storageToSelect = selection;
        m_storageRefresh.start(MilliSeconds{ 0u });
    }

    std::wstring DocumentsBrowserBase::storagePathError(std::filesystem::path& path,
        const DocumentsFolder* editedStorage) const
    {
        if (!path.is_absolute())
        {
            return L"Enter an absolute folder path.";
        }
        if (editedStorage && sameDirectory(editedStorage->directory(), path))
        {
            path = editedStorage->directory();
            return {};
        }
        std::error_code error;
        const std::filesystem::path selected = std::filesystem::canonical(path, error);
        if (error || !std::filesystem::is_directory(selected, error))
        {
            return error ? L"Could not open the storage folder. " + errorDescription(error)
                : L"Choose an existing folder.";
        }
        for (const StorageEntry& entry : m_storages)
        {
            if (entry.folder->available() && sameDirectory(entry.folder->directory(), selected))
            {
                return L"That folder is already a storage.";
            }
        }
        path = selected;
        return {};
    }

    std::filesystem::path DocumentsBrowserBase::storageToDelete(const DocumentsFolder& storage,
        std::error_code& error) const
    {
        const std::filesystem::path target = storage.directoryForDeletion(error);
        if (target.empty())
        {
            return {};
        }
        for (const StorageEntry& entry : m_storages)
        {
            if (entry.folder.get() == &storage || !entry.folder->available()
                || entry.folder->directory().empty())
            {
                continue;
            }
            const std::filesystem::path other =
                std::filesystem::weakly_canonical(entry.folder->directory(), error);
            if (error || std::mismatch(target.begin(), target.end(), other.begin(), other.end()).first
                == target.end())
            {
                return {};
            }
        }
        return target;
    }
}
