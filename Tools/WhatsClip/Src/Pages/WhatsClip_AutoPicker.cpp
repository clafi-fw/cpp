module ClaFi.Tools.WhatsClip.AutoPicker;

import ClaFi.Controls.ComboBox;
import ClaFi.Controls.TextItems;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    std::optional<std::size_t> AutoPicker::manualEntryIndex() const
    {
        if (usesAutoDetection())
            return std::nullopt;

        // The first combo box item is Auto. The remaining items follow the entry order.
        return selectedItemIndex().value() - 1;
    }

    void AutoPicker::setDetectedName(const std::wstring_view value)
    {
        m_detectedName = value;
        invalidate();
    }

    void AutoPicker::adjustMainText(AdjustTextEvent& event) const
    {
        if (!usesAutoDetection() || m_detectedName.empty())
        {
            ComboBox::adjustMainText(event);
            return;
        }

        event.text << SizedText{
            m_fontSize,
            m_detectedName,
            ColoredText{ InkGrade::Muted, k_autoSuffix }
        };
    }

    bool AutoPicker::usesAutoDetection() const
    {
        return selectedItemIndex().value_or(k_autoItemIndex) == k_autoItemIndex;
    }

    Controls::TextItems AutoPicker::itemsWithAuto(const EntryNames& names, const float fontSize)
    {
        Controls::TextItems items{};
        items.push_back(Controls::TextItem{ itemText(L"Auto", fontSize) });
        for (const std::wstring_view name : names)
            items.push_back(Controls::TextItem{ itemText(name, fontSize) });

        return items;
    }

    Text AutoPicker::itemText(const std::wstring_view name, const float fontSize)
    {
        return Text{ SizedText{ fontSize, name } };
    }
}
