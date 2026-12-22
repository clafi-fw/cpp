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
import ClaFi.Controls.TextBox;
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
            [[nodiscard]] bool hasRequiredElement(std::wstring_view name) const;
            RequiredElementItem& appendElementItem(std::wstring_view name);
            void acceptElementName(RequiredElementItem&, AcceptEditEvent&);
            void showElementMenu(ContextPopupEvent&);
            void connectCommands();
            void addRequiredElement();
            void copySelectedElementNames(InputStamp);
            void pasteElementNames();
            void deleteSelectedElements();
        private:
            BrowserTabs m_tabs;
            Dom::Value<AppTheme> m_originalFileTheme{ nullptr, AppTheme{} };
            ThemePage* m_openThemePage{};
            RequiredElements m_originalRequiredElements{};
            bool m_isReadOnly{};
            Panel& m_requiredElementsPage;
            StackView& m_requiredElementsList;
            RequiredElementItem* m_pendingNewElement{};
            const Action* m_pendingAction{};
            UiTimer m_editTimer{};
        };

        ThemePropertiesPanel::ThemePropertiesPanel(const CreateParams& params, BrowserTabs tabs)
            :
            DocumentPropertiesPanel{ params },
            m_tabs{ tabs },
            m_requiredElementsPage{ addPage<Panel>(
                BodyProps{ Padding{ 12.0f, 8.0f }, Spacing{ 0.0f, 8.0f } }, L"Required elements"
            ).page },
            m_requiredElementsList{ m_requiredElementsPage.createBody<ScrollBox>(
                ScrollBars::Vertical, Elements::Section, Border{ Thickness::Thin }
            ).createBody<StackView>(
                Orientation::HorizontalWrap, SelectionMode::Multi,
                Padding{ 6.0f }, Spacing{ 4.0f }, VerticalAlign::Top
            ) }
        {
            pageControl().onCurrentItemChange([this](CurrentItemChangeEvent&) {
                if (m_requiredElementsPage.shown())
                {
                    m_requiredElementsList.setFocus();
                }
            });
            ToolBar& tools = m_requiredElementsPage.createTopBar<ToolBar>();
            for (Action* action : s_commands)
            {
                tools.add<ToolButton>(IconSize{ 18.0f }, ButtonLayout::IconOnly, *action);
            }
            m_requiredElementsPage.createBottomBar<Label>(
                WordWrap::Yes,
                Text{ L"Paste the Theme compatibility list from Information." }
            );
            m_requiredElementsList.onSelectionChange([](StackView::SelectionChangeEvent&) {
                Action::invalidateAll({ StdActions::cut, StdActions::copy, StdActions::rename, StdActions::del });
            });
            m_requiredElementsList.parentAs<ScrollBox>().connectEvent(
                this, &ThemePropertiesPanel::showElementMenu);
            connectCommands();

            // Wait for the menu or the edit event to finish before changing the list.
            m_editTimer.onTick([this](TimerEvent&) {
                const Action* action = std::exchange(m_pendingAction, nullptr);
                if (!action && m_pendingNewElement)
                {
                    std::exchange(m_pendingNewElement, nullptr)->deleteSelf();
                    m_requiredElementsPage.topBar()->invalidateChildrenStates();
                }
                else if (action == &s_add)
                {
                    addRequiredElement();
                }
                else if (action == &StdActions::rename)
                {
                    if (Control* item = m_requiredElementsList.selection().singleItem())
                    {
                        static_cast<RequiredElementItem*>(item)->openEditor();
                    }
                }
                else if (action == &StdActions::cut || action == &StdActions::del)
                {
                    deleteSelectedElements();
                }
            });
        }

        bool ThemePropertiesPanel::readProperties(const DocumentPropertiesTarget& target,
            Control& owner)
        {
            m_openThemePage = static_cast<ThemePage*>(target.page);
            if (!m_openThemePage && !readTheme(target.file, m_originalFileTheme, owner))
            {
                return false;
            }
            m_originalRequiredElements = m_openThemePage
                ? m_openThemePage->tabTheme().properties.requiredElements
                : m_originalFileTheme.get().properties.requiredElements;
            m_isReadOnly = !target.storage.canWriteFile(target.file);
            for (const std::wstring& name : m_originalRequiredElements)
            {
                appendElementItem(name);
            }
            if (m_openThemePage && !m_isReadOnly)
            {
                form().onClose([this](FormCloseEvent&) {
                    const RequiredElements required = requiredElementNames();
                    if (required != m_originalRequiredElements)
                    {
                        m_openThemePage->setRequiredElements(required);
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
            if (!Dom::sameValue(current, m_originalFileTheme))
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
                if (Dom::sameValue(document.documentNode(), m_originalFileTheme))
                    static_cast<ThemePage&>(document).setRequiredElements(required);
            });
        }

        RequiredElements ThemePropertiesPanel::requiredElementNames() const
        {
            RequiredElements result{};
            for (const CheckBox& item : m_requiredElementsList.controlsAs<CheckBox>())
            {
                if (&item != m_pendingNewElement)
                {
                    result.push_back(item.text().plainText());
                }
            }
            return result;
        }

        bool ThemePropertiesPanel::hasRequiredElement(const std::wstring_view name) const
        {
            return std::ranges::any_of(m_requiredElementsList.controlsAs<CheckBox>(),
                [name](const CheckBox& item) {
                    return item.text().plainText() == name;
                });
        }

        RequiredElementItem& ThemePropertiesPanel::appendElementItem(const std::wstring_view name)
        {
            RequiredElementItem& item = m_requiredElementsList.add<RequiredElementItem>(
                Text{ name }, HorizontalAlign::Left);
            if (!m_isReadOnly)
            {
                item.onAcceptEdit([this, &item](AcceptEditEvent& event) {
                    acceptElementName(item, event);
                });
            }
            item.onContextPopup([this, &item](ContextPopupEvent& event) {
                if (!m_requiredElementsList.selection().contains(&item))
                {
                    m_requiredElementsList.setCurrentItem(item);
                }
                showElementMenu(event);
            });
            return item;
        }

        void ThemePropertiesPanel::acceptElementName(RequiredElementItem& item, AcceptEditEvent& event)
        {
            const std::wstring_view name = trimmed(event.text.plainText());
            if (name.empty() || name.find(L',') != name.npos
                || !TextBox::isValidSingleLine(name))
            {
                event.refuse(L"Enter one element name without commas or line breaks.");
                return;
            }
            const bool changed = name != item.text().plainText();
            if (!changed && !item.isNewElement)
            {
                return;
            }
            if (changed && hasRequiredElement(name))
            {
                event.refuse(L"This element is already required.");
                return;
            }
            item.text() = Text{ name };
            if (item.isNewElement)
            {
                item.isNewElement = false;
                m_pendingNewElement = nullptr;
                m_requiredElementsList.setCurrentItem(item);
            }
            item.invalidateFormAlign();
            propertiesChanged();
        }

        void ThemePropertiesPanel::showElementMenu(ContextPopupEvent& event)
        {
            Menu::executeContext(m_requiredElementsList, event, s_commands, {
                .propagation = ContextPropagation::StopAlways
            });
        }

        void ThemePropertiesPanel::connectCommands()
        {
            const auto bind = [this](Action& action, auto enabled, auto run) {
                bindAction(*this, action, [this, enabled](GetActionStateEvent& event) {
                    if (m_requiredElementsPage.shown())
                    {
                        event.claim({ .enabled = !m_pendingNewElement && enabled() });
                    }
                }, std::move(run));
            };
            const auto runEditActionLater = [this](ActionClickEvent& event) {
                m_pendingAction = &event.action;
                m_editTimer.post();
            };
            const auto canRemove = [this] {
                return !m_isReadOnly && !m_requiredElementsList.selection().empty();
            };
            bind(s_add, [this] {
                return !m_isReadOnly;
            }, [this, runEditActionLater](ActionClickEvent& event) {
                m_requiredElementsList.setFocus();
                runEditActionLater(event);
            });
            bind(StdActions::copy, [this] {
                return !m_requiredElementsList.selection().empty();
            }, [this](ActionClickEvent& event) {
                copySelectedElementNames(event.stamp);
            });
            bind(StdActions::cut, canRemove, [this, runEditActionLater](ActionClickEvent& event) {
                copySelectedElementNames(event.stamp);
                runEditActionLater(event);
            });
            bind(StdActions::del, canRemove, runEditActionLater);
            bind(StdActions::rename, [this] {
                return !m_isReadOnly && m_requiredElementsList.selection().singleItem();
            }, runEditActionLater);
            bind(StdActions::paste, [this] {
                const Transfer::FormatList formats{ Transfer::PlainText::format() };
                return !m_isReadOnly
                    && formContext().clipboard().findFormatMatch(formats).has_value();
            }, [this] {
                pasteElementNames();
            });
        }

        void ThemePropertiesPanel::addRequiredElement()
        {
            if (!m_requiredElementsPage.shown() || m_pendingNewElement)
            {
                return;
            }
            const RequiredElements reserved = requiredElementNames();
            const std::wstring name = m_openThemePage
                ? newElementName(m_openThemePage->tabTheme().styles, reserved)
                : newElementName(m_originalFileTheme.get().styles, reserved);
            m_pendingNewElement = &appendElementItem(name);
            m_pendingNewElement->isNewElement = true;
            m_pendingNewElement->onEditFinished(
                [this, item = m_pendingNewElement](EditFinishedEvent& event) {
                    if (event.result != EditResult::Accepted && m_pendingNewElement == item)
                    {
                        // The row owns the event handler. Delete it after dispatch.
                        m_editTimer.post();
                    }
                });
            m_pendingNewElement->scrollIntoViewOnAlign();
            if (!m_pendingNewElement->openEditor())
            {
                m_editTimer.post();
            }
        }

        void ThemePropertiesPanel::copySelectedElementNames(const InputStamp stamp)
        {
            std::wstring line{};
            for (const CheckBox& item : m_requiredElementsList.controlsAs<CheckBox>())
            {
                if (m_requiredElementsList.selection().contains(&item))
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

        void ThemePropertiesPanel::pasteElementNames()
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
                if (!name.empty() && TextBox::isValidSingleLine(name)
                    && !hasRequiredElement(name))
                {
                    added.push_back(&appendElementItem(name));
                }
            }
            if (!added.empty())
            {
                m_requiredElementsList.setCurrentItem(added.front());
                m_requiredElementsList.setSelection(added);
                propertiesChanged();
            }
        }

        void ThemePropertiesPanel::deleteSelectedElements()
        {
            const ItemsViewSelection& selected = m_requiredElementsList.selection();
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
