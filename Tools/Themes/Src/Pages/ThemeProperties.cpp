module Themes_App.ThemesBrowser;

import Themes_App.Elements;
import Themes_App.ThemePage;

import ClaFi.Browser.Control;
import ClaFi.Documents.Browser;
import ClaFi.Documents.Folder;
import ClaFi.Documents.Page;
import ClaFi.Application.ThemesManager_Serializers;

import ClaFi.Controls.Base.Container;
import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Base.StackBase;
import ClaFi.Controls.Button;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.InPlaceEdit;
import ClaFi.Controls.Label;
import ClaFi.Controls.Menu;
import ClaFi.Controls.PageControl;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.StackView;
import ClaFi.Controls.TabbedBox;
import ClaFi.Controls.TabStrip;
import ClaFi.Controls.ToolBar;
import ClaFi.Icons.MessageIcons;
import ClaFi.Icons.PlusMark;
import ClaFi.StdActions;

import ClaFi.Dom.Formats.ClaFi;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Styles;
import ClaFi.Core.AppTheme_Theme;
import ClaFi.Core.Context.AppContext;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.DomEngine;
import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.Foundation;
import ClaFi.Core.Transfer.Clipboard;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Source;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Timer;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace Themes_App
{
    using Documents::DocumentPropertiesTarget;

    namespace
    {
        using BrowserTabs = ContainerBase::ControlsAs<BrowserTab>;

        [[nodiscard]] bool readTheme(const std::filesystem::path& file, Dom::Value<AppTheme>& node,
            Control& owner)
        {
            std::error_code error;
            if (Dom::FileFormat::ClaFi{}.loadSectionFromFile(node, file, error))
            {
                return true;
            }
            Text message = Icons::messageText(MessageIcon::Error, L"Could not read ");
            message << owner.appContext().fileLink(file) << L".";
            if (error)
            {
                message << L" " << errorDescription(error);
            }
            ContextMessage::show(owner, std::move(message));
            return false;
        }

        Action s_add{
            Text{ L"Add" }, TooltipText{ L"Add a required element" },
            Action::OnDrawIcon{ Icons::PlusMark::draw }
        };

        const ActionList s_commands{
            &s_add, &StdActions::cut, &StdActions::copy, &StdActions::paste, &StdActions::rename,
            &StdActions::del
        };

        [[nodiscard]] std::wstring_view trimmed(const std::wstring_view value)
        {
            constexpr std::wstring_view k_blanks = L" \t\r\n\u00A0";
            const std::size_t first = value.find_first_not_of(k_blanks);
            if (first == value.npos)
            {
                return {};
            }
            return value.substr(first, value.find_last_not_of(k_blanks) - first + 1);
        }

        class RequiredElementItem final : public WithInPlaceEdit<CheckBox>
        {
        public:
            using WithInPlaceEdit<CheckBox>::WithInPlaceEdit;
            bool adding{};
        protected:
            [[nodiscard]] EditorMode editorMode() const override;
            [[nodiscard]] bool offerUnchangedText() const override { return adding; }
            [[nodiscard]] FloatPoint editorMaxTextSize(const FloatRect&) const override;
        };

        [[nodiscard]] RequiredElementItem* singleSelection(StackView& list)
        {
            const ItemsViewSelection& selected = list.selection();
            if (selected.empty() || std::next(selected.begin()) != selected.end())
            {
                return nullptr;
            }
            return static_cast<RequiredElementItem*>(*selected.begin());
        }

        EditorMode RequiredElementItem::editorMode() const
        {
            if (!adding && singleSelection(*static_cast<StackView*>(parent())) != this)
            {
                return EditorMode::None;
            }
            return WithInPlaceEdit<CheckBox>::editorMode();
        }

        FloatPoint RequiredElementItem::editorMaxTextSize(const FloatRect&) const
        {
            return {};
        }

        class ThemePropertiesPanel final : public Documents::DocumentPropertiesPanel
        {
        public:
            ThemePropertiesPanel(const CreateParams&, BrowserTabs tabs);
        public:
            [[nodiscard]] bool readProperties(const DocumentPropertiesTarget&, Control& owner) override;
            [[nodiscard]] bool hasUnsavedEdits() const override;
            [[nodiscard]] bool writeProperties(const DocumentPropertiesTarget&,
                Control& acceptButton) override;
        private:
            [[nodiscard]] RequiredElements names() const;
            [[nodiscard]] bool hasName(std::wstring_view name) const;
            RequiredElementItem& append(std::wstring_view name);
            void acceptName(RequiredElementItem&, AcceptEditEvent&);
            void showMenu(ContextPopupEvent&);
            void getCommandState(GetActionStateEvent&);
            void runCommand(ActionClickEvent&);
            void addName();
            void copySelection(InputStamp);
            void paste();
            void deleteSelection();
        private:
            BrowserTabs m_tabs;
            Dom::Value<AppTheme> m_saved{ nullptr, AppTheme{} };
            ThemePage* m_openPage{};
            RequiredElements m_original{};
            bool m_readOnly{};
            Panel& m_page;
            StackView& m_list;
            RequiredElementItem* m_newItem{};
            ScopedEventConnection m_alignedRequest{};
            const Action* m_pending{};
            UiTimer m_editTimer{};
        };

        ThemePropertiesPanel::ThemePropertiesPanel(const CreateParams& params, BrowserTabs tabs)
            :
            DocumentPropertiesPanel{ params },
            m_tabs{ tabs },
            m_page{ pageControl().add<Panel>(Padding{ 12.0f, 8.0f }, Spacing{ 0.0f, 8.0f }) },
            m_list{ m_page.createBody<ScrollBox>(
                ScrollBars::Vertical, Elements::Section, Border{ Thickness::Thin }
            ).createBody<StackView>(
                Orientation::HorizontalWrap, SelectionMode::Multi, DragMode::EasySelect,
                Padding{ 6.0f }, Spacing{ 4.0f }, VerticalAlign::Top
            ) }
        {
            strip().addTab(L"Required elements", Page{ m_page });
            pageControl().onCurrentItemChange([this](CurrentItemChangeEvent&) {
                if (m_page.visible())
                {
                    m_list.setFocus();
                }
            });
            ToolBar& tools = m_page.createTopBar<ToolBar>();
            for (Action* action : s_commands)
            {
                tools.add<ToolButton>(IconSize{ 18.0f }, ButtonViewMode::IconOnly, *action);
            }
            m_page.createBottomBar<Label>(
                WordWrap::Yes,
                Text{ L"Paste the Theme compatibility list from Information." }
            );
            m_list.onSelectionChange([](SelectionChangeEvent&) {
                StdActions::cut.invalidateState();
                StdActions::copy.invalidateState();
                StdActions::rename.invalidateState();
                StdActions::del.invalidateState();
            });
            m_list.parentAs<ScrollBox>().onContextPopup([this](ContextPopupEvent& event) {
                showMenu(event);
            });
            onGetActionState([this](GetActionStateEvent& event) {
                if (m_page.visible())
                {
                    getCommandState(event);
                }
            });
            onActionClick([this](ActionClickEvent& event) {
                runCommand(event);
            });

            // Let the menu close before opening the editor or deleting its target.
            m_editTimer.onTick([this](TimerEvent&) {
                const Action* action = std::exchange(m_pending, nullptr);
                if (action == &s_add)
                {
                    addName();
                }
                else if (action == &StdActions::rename)
                {
                    if (RequiredElementItem* item = singleSelection(m_list))
                    {
                        item->openEditor();
                    }
                }
                else if (action == &StdActions::cut || action == &StdActions::del)
                {
                    deleteSelection();
                }
            });
        }

        bool ThemePropertiesPanel::readProperties(const DocumentPropertiesTarget& target,
            Control& owner)
        {
            m_openPage = static_cast<ThemePage*>(target.page);
            if (!m_openPage && !readTheme(target.file, m_saved, owner))
            {
                return false;
            }
            m_original = m_openPage ? m_openPage->tabTheme().properties.requiredElements
                : m_saved.get().properties.requiredElements;
            m_readOnly = !target.storage.canWriteFile(target.file);
            for (const std::wstring& name : m_original)
            {
                append(name);
            }
            if (m_openPage && !m_readOnly)
            {
                form().onClose([this](FormCloseEvent&) {
                    const RequiredElements required = names();
                    if (required != m_original)
                    {
                        m_openPage->setRequiredElements(required);
                    }
                });
            }
            return true;
        }

        bool ThemePropertiesPanel::hasUnsavedEdits() const
        {
            return names() != m_original;
        }

        bool ThemePropertiesPanel::writeProperties(const DocumentPropertiesTarget& target,
            Control& acceptButton)
        {
            Dom::Value<AppTheme> current{ nullptr, AppTheme{} };
            if (!readTheme(target.file, current, acceptButton))
            {
                return false;
            }
            const Text file = acceptButton.appContext().fileLink(target.file);
            if (!Dom::sameValue(current, m_saved))
            {
                ContextMessage::show(acceptButton, Text{ file,
                    L" changed while Properties was open. Reopen Properties to edit it." });
                return false;
            }
            const RequiredElements required = names();
            AppTheme theme = current.get();
            theme.properties.requiredElements = required;
            addMissingElements(theme);
            current.set(theme);
            std::error_code error;
            if (!target.storage.saveDocument(current, target.file, error))
            {
                Text message = Icons::messageText(MessageIcon::Error, L"Could not save ");
                message << file << L".";
                if (error)
                {
                    message << L" " << errorDescription(error);
                }
                ContextMessage::show(acceptButton, std::move(message));
                return false;
            }
            for (BrowserTab& tab : m_tabs)
            {
                if (tab.page() && tab.page()->tag().value == Documents::k_documentPageTag)
                {
                    auto& page = static_cast<ThemePage&>(*tab.page());
                    if (page.documentFile() == target.file
                        && Dom::sameValue(page.documentNode(), m_saved))
                    {
                        page.setRequiredElements(required);
                    }
                }
            }
            return true;
        }

        RequiredElements ThemePropertiesPanel::names() const
        {
            RequiredElements result{};
            for (const CheckBox& item : m_list.controlsAs<CheckBox>())
            {
                if (&item != m_newItem)
                {
                    result.push_back(item.text().plainText());
                }
            }
            return result;
        }

        bool ThemePropertiesPanel::hasName(const std::wstring_view name) const
        {
            return std::ranges::any_of(m_list.controlsAs<CheckBox>(), [name](const CheckBox& item) {
                return item.text().plainText() == name;
            });
        }

        RequiredElementItem& ThemePropertiesPanel::append(const std::wstring_view name)
        {
            RequiredElementItem& item = m_list.add<RequiredElementItem>(Text{ name }, HorizontalAlign::Left);
            if (!m_readOnly)
            {
                item.onAcceptEdit([this, &item](AcceptEditEvent& event) {
                    acceptName(item, event);
                });
            }
            item.onContextPopup([this, &item](ContextPopupEvent& event) {
                if (!m_list.selection().contains(&item))
                {
                    m_list.setCurrentItem(item);
                }
                showMenu(event);
            });
            return item;
        }

        void ThemePropertiesPanel::acceptName(RequiredElementItem& item, AcceptEditEvent& event)
        {
            const std::wstring_view name = trimmed(event.text.plainText());
            if (name.empty() || name.find_first_of(L",\r\n") != name.npos)
            {
                event.refuse(L"Enter one element name without commas or line breaks.");
                return;
            }
            const bool changed = name != item.text().plainText();
            if (!changed && !item.adding)
            {
                return;
            }
            if (changed && hasName(name))
            {
                event.refuse(L"This element is already required.");
                return;
            }
            item.text() = Text{ name };
            if (item.adding)
            {
                item.adding = false;
                m_newItem = nullptr;
                m_list.setCurrentItem(item);
            }
            item.invalidateFormAlign();
            propertiesChanged();
        }

        void ThemePropertiesPanel::showMenu(ContextPopupEvent& event)
        {
            event.stopPropagation();
            Menu menu{ m_list };
            menu.addActions(s_commands);
            menu.execute();
        }

        void ThemePropertiesPanel::getCommandState(GetActionStateEvent& event)
        {
            const bool selected = !m_list.selection().empty();
            if (&event.action == &s_add)
            {
                event.claim({ .enabled = !m_readOnly });
            }
            else if (m_newItem && std::ranges::find(s_commands, &event.action) != s_commands.end())
            {
                event.claim({ .enabled = false });
            }
            else if (&event.action == &StdActions::copy)
            {
                event.claim({ .enabled = selected });
            }
            else if (&event.action == &StdActions::cut || &event.action == &StdActions::del)
            {
                event.claim({ .enabled = !m_readOnly && selected });
            }
            else if (&event.action == &StdActions::rename)
            {
                event.claim({ .enabled = !m_readOnly && singleSelection(m_list) });
            }
            else if (&event.action == &StdActions::paste)
            {
                const Transfer::FormatList formats{ Transfer::PlainText::format() };
                event.claim({ .enabled = !m_readOnly && formContext().clipboard().accepts(formats).has_value() });
            }
        }

        void ThemePropertiesPanel::runCommand(ActionClickEvent& event)
        {
            if (&event.action == &StdActions::copy || &event.action == &StdActions::cut)
            {
                copySelection(event.stamp);
            }
            if (&event.action == &StdActions::paste)
            {
                paste();
            }
            else if (&event.action == &s_add || &event.action == &StdActions::rename
                || &event.action == &StdActions::cut || &event.action == &StdActions::del)
            {
                if (&event.action == &s_add)
                {
                    m_list.setFocus();
                }
                m_pending = &event.action;
                m_editTimer.start(MilliSeconds{ 0u });
            }
        }

        void ThemePropertiesPanel::addName()
        {
            m_alignedRequest = {};
            if (!m_newItem)
            {
                const RequiredElements reserved = names();
                const std::wstring name = m_openPage
                    ? newElementName(m_openPage->tabTheme().styles, reserved)
                    : newElementName(m_saved.get().styles, reserved);
                m_newItem = &append(name);
                m_newItem->adding = true;
                m_newItem->scrollIntoViewOnAlign();
            }
            // Wait for the new row to wrap and scroll before placing the editor over its name.
            if (!form().contentAligned())
            {
                m_alignedRequest = form().onAligned([this](FormAlignedEvent&) {
                    m_pending = &s_add;
                    m_editTimer.start(MilliSeconds{ 0u });
                });
                return;
            }
            if (m_page.visible())
            {
                m_newItem->openEditor();
            }
            if (m_newItem)
            {
                std::exchange(m_newItem, nullptr)->deleteSelf();
                m_page.topBar()->invalidateChildrenStates();
            }
        }

        void ThemePropertiesPanel::copySelection(const InputStamp stamp)
        {
            std::wstring line{};
            for (const CheckBox& item : m_list.controlsAs<CheckBox>())
            {
                if (m_list.selection().contains(&item))
                {
                    if (!line.empty())
                    {
                        line.append(L", ");
                    }
                    line.append(item.text().plainText());
                }
            }
            Transfer::Source source{};
            source.add<Transfer::PlainText>(std::move(line));
            formContext().clipboard().set(std::move(source), stamp);
        }

        void ThemePropertiesPanel::paste()
        {
            Transfer::Offer* offer = formContext().clipboard().offer();
            if (!offer)
            {
                return;
            }
            const std::optional<std::wstring> line = Transfer::take<Transfer::PlainText>(*offer);
            if (!line)
            {
                return;
            }
            std::vector<Control*> added{};
            for (const auto field : *line | std::views::split(L','))
            {
                const std::wstring_view name = trimmed({ field.begin(), field.end() });
                if (!name.empty() && name.find_first_of(L"\r\n") == name.npos && !hasName(name))
                {
                    added.push_back(&append(name));
                }
            }
            if (!added.empty())
            {
                m_list.setCurrentItem(added.front());
                m_list.setSelection(added);
                propertiesChanged();
            }
        }

        void ThemePropertiesPanel::deleteSelection()
        {
            const ItemsViewSelection& selected = m_list.selection();
            const std::vector<Control*> items{ selected.begin(), selected.end() };
            for (Control* item : items)
            {
                item->deleteSelf();
            }
            propertiesChanged();
        }
    }

    Documents::DocumentPropertiesPanel& ThemesBrowser::createDocumentPropertiesPanel(Panel& parent)
    {
        return parent.createBody<ThemePropertiesPanel>(tabs());
    }
}
