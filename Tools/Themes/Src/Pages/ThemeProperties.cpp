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
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.Props;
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
            ContextMessage::show(owner, Icons::fileErrorText(L"Could not read ",
                owner.appContext().fileLink(file), error));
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
            return trimmedView(value, k_blanks);
        }

        class RequiredElementItem final : public WithInPlaceEdit<CheckBox>
        {
        public:
            using WithInPlaceEdit<CheckBox>::WithInPlaceEdit;
            bool isNewElement{};
        protected:
            [[nodiscard]] EditorAccess editorAccess() const override;
            [[nodiscard]] bool shouldSubmitUnchangedText() const override { return isNewElement; }
            [[nodiscard]] FloatPoint editorMaxTextSize(const FloatRect&) const override;
        };

        EditorAccess RequiredElementItem::editorAccess() const
        {
            if (!isNewElement && parentAs<StackView>().selection().singleItem() != this)
            {
                return EditorAccess::None;
            }
            return WithInPlaceEdit<CheckBox>::editorAccess();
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
            [[nodiscard]] RequiredElements requiredElementNames() const;
            [[nodiscard]] bool hasName(std::wstring_view name) const;
            RequiredElementItem& append(std::wstring_view name);
            void acceptElementName(RequiredElementItem&, AcceptEditEvent&);
            void showMenu(ContextPopupEvent&);
            void connectCommands();
            void addRequiredElement();
            void copySelection(InputStamp);
            void paste();
            void deleteSelection();
        private:
            BrowserTabs m_tabs;
            Dom::Value<AppTheme> m_saved{ nullptr, AppTheme{} };
            ThemePage* m_openPage{};
            RequiredElements m_originalRequiredElements{};
            bool m_readOnly{};
            Panel& m_page;
            StackView& m_list;
            RequiredElementItem* m_pendingElement{};
            const Action* m_pendingAction{};
            UiTimer m_editTimer{};
        };

        ThemePropertiesPanel::ThemePropertiesPanel(const CreateParams& params, BrowserTabs tabs)
            :
            DocumentPropertiesPanel{ params },
            m_tabs{ tabs },
            m_page{ addPage<Panel>(
                BodyProps{ Padding{ 12.0f, 8.0f }, Spacing{ 0.0f, 8.0f } }, L"Required elements"
            ).page },
            m_list{ m_page.createBody<ScrollBox>(
                ScrollBars::Vertical, Elements::Section, Border{ Thickness::Thin }
            ).createBody<StackView>(
                Orientation::HorizontalWrap, SelectionMode::Multi,
                Padding{ 6.0f }, Spacing{ 4.0f }, VerticalAlign::Top
            ) }
        {
            pageControl().onCurrentItemChange([this](CurrentItemChangeEvent&) {
                if (m_page.visible())
                {
                    m_list.setFocus();
                }
            });
            ToolBar& tools = m_page.createTopBar<ToolBar>();
            for (Action* action : s_commands)
            {
                tools.add<ToolButton>(IconSize{ 18.0f }, ButtonLayout::IconOnly, *action);
            }
            m_page.createBottomBar<Label>(
                WordWrap::Yes,
                Text{ L"Paste the Theme compatibility list from Information." }
            );
            m_list.onSelectionChange([](StackView::SelectionChangeEvent&) {
                Action::invalidateAll({ StdActions::cut, StdActions::copy, StdActions::rename, StdActions::del });
            });
            m_list.parentAs<ScrollBox>().connectEvent(this, &ThemePropertiesPanel::showMenu);
            connectCommands();

            // Wait for the menu or the edit event to finish before changing the list.
            m_editTimer.onTick([this](TimerEvent&) {
                const Action* action = std::exchange(m_pendingAction, nullptr);
                if (!action && m_pendingElement)
                {
                    std::exchange(m_pendingElement, nullptr)->deleteSelf();
                    m_page.topBar()->invalidateChildrenStates();
                }
                else if (action == &s_add)
                {
                    addRequiredElement();
                }
                else if (action == &StdActions::rename)
                {
                    if (Control* item = m_list.selection().singleItem())
                    {
                        static_cast<RequiredElementItem*>(item)->openEditor();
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
            m_originalRequiredElements = m_openPage
                ? m_openPage->tabTheme().properties.requiredElements
                : m_saved.get().properties.requiredElements;
            m_readOnly = !target.storage.canWriteFile(target.file);
            for (const std::wstring& name : m_originalRequiredElements)
            {
                append(name);
            }
            if (m_openPage && !m_readOnly)
            {
                form().onClose([this](FormCloseEvent&) {
                    const RequiredElements required = requiredElementNames();
                    if (required != m_originalRequiredElements)
                    {
                        m_openPage->setRequiredElements(required);
                    }
                });
            }
            return true;
        }

        bool ThemePropertiesPanel::hasUnsavedEdits() const
        {
            return requiredElementNames() != m_originalRequiredElements;
        }

        bool ThemePropertiesPanel::writeProperties(const DocumentPropertiesTarget& target,
            Control& acceptButton)
        {
            Dom::Value<AppTheme> current{ nullptr, AppTheme{} };
            if (!readTheme(target.file, current, acceptButton))
            {
                return false;
            }
            if (!Dom::sameValue(current, m_saved))
            {
                target.reportConflict(acceptButton);
                return false;
            }
            const RequiredElements required = requiredElementNames();
            AppTheme theme = current.get();
            theme.properties.requiredElements = required;
            addMissingElements(theme);
            current.set(theme);
            return target.save(acceptButton, current, m_tabs, [&](Documents::DocumentPage& document) {
                if (Dom::sameValue(document.documentNode(), m_saved))
                    static_cast<ThemePage&>(document).setRequiredElements(required);
            });
        }

        RequiredElements ThemePropertiesPanel::requiredElementNames() const
        {
            RequiredElements result{};
            for (const CheckBox& item : m_list.controlsAs<CheckBox>())
            {
                if (&item != m_pendingElement)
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
                    acceptElementName(item, event);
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

        void ThemePropertiesPanel::acceptElementName(RequiredElementItem& item, AcceptEditEvent& event)
        {
            const std::wstring_view name = trimmed(event.text.plainText());
            if (name.empty() || name.find(L',') != name.npos
                || !SingleLinePrompt::isValidSingleLine(name))
            {
                event.refuse(L"Enter one element name without commas or line breaks.");
                return;
            }
            const bool changed = name != item.text().plainText();
            if (!changed && !item.isNewElement)
            {
                return;
            }
            if (changed && hasName(name))
            {
                event.refuse(L"This element is already required.");
                return;
            }
            item.text() = Text{ name };
            if (item.isNewElement)
            {
                item.isNewElement = false;
                m_pendingElement = nullptr;
                m_list.setCurrentItem(item);
            }
            item.invalidateFormAlign();
            propertiesChanged();
        }

        void ThemePropertiesPanel::showMenu(ContextPopupEvent& event)
        {
            Menu::executeContext(m_list, event, s_commands, {
                .propagation = ContextPropagation::StopAlways
            });
        }

        void ThemePropertiesPanel::connectCommands()
        {
            const auto bind = [this](Action& action, auto enabled, auto run) {
                bindAction(*this, action, [this, enabled](GetActionStateEvent& event) {
                    if (m_page.visible())
                    {
                        event.claim({ .enabled = !m_pendingElement && enabled() });
                    }
                }, std::move(run));
            };
            const auto defer = [this](ActionClickEvent& event) {
                m_pendingAction = &event.action;
                m_editTimer.post();
            };
            const auto canRemove = [this] { return !m_readOnly && !m_list.selection().empty(); };
            bind(s_add, [this] { return !m_readOnly; }, [this, defer](ActionClickEvent& event) {
                m_list.setFocus();
                defer(event);
            });
            bind(StdActions::copy, [this] { return !m_list.selection().empty(); },
                [this](ActionClickEvent& event) { copySelection(event.stamp); });
            bind(StdActions::cut, canRemove, [this, defer](ActionClickEvent& event) {
                copySelection(event.stamp);
                defer(event);
            });
            bind(StdActions::del, canRemove, defer);
            bind(StdActions::rename, [this] { return !m_readOnly && m_list.selection().singleItem(); }, defer);
            bind(StdActions::paste, [this] {
                const Transfer::FormatList formats{ Transfer::PlainText::format() };
                return !m_readOnly
                    && formContext().clipboard().findFormatMatch(formats).has_value();
            }, [this] { paste(); });
        }

        void ThemePropertiesPanel::addRequiredElement()
        {
            if (!m_page.visible() || m_pendingElement)
            {
                return;
            }
            const RequiredElements reserved = requiredElementNames();
            const std::wstring name = m_openPage
                ? newElementName(m_openPage->tabTheme().styles, reserved)
                : newElementName(m_saved.get().styles, reserved);
            m_pendingElement = &append(name);
            m_pendingElement->isNewElement = true;
            m_pendingElement->onEditFinished([this, item = m_pendingElement](EditFinishedEvent& event) {
                if (event.result != EditResult::Accepted && m_pendingElement == item)
                {
                    // The row owns the event handler. Delete it after dispatch.
                    m_editTimer.post();
                }
            });
            m_pendingElement->scrollIntoViewOnAlign();
            if (!m_pendingElement->openEditor())
            {
                m_editTimer.post();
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
            formContext().clipboard().setText(std::move(line), stamp);
        }

        void ThemePropertiesPanel::paste()
        {
            Transfer::Offer* offer = formContext().clipboard().offer();
            if (!offer)
            {
                return;
            }
            const std::optional<std::wstring> line =
                Transfer::readContent<Transfer::PlainText>(*offer);
            if (!line)
            {
                return;
            }
            std::vector<Control*> added{};
            for (const auto field : *line | std::views::split(L','))
            {
                const std::wstring_view name = trimmed({ field.begin(), field.end() });
                if (!name.empty() && SingleLinePrompt::isValidSingleLine(name) && !hasName(name))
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
