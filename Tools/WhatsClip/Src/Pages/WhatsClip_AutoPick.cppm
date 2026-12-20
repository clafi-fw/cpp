export module ClaFi.Tools.WhatsClip.AutoPick;

import ClaFi.Controls.ComboBox;
import ClaFi.Controls.TextItems;

import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    // Auto displays the detected name on the button and stays first in the list.
    export class AutoPicker : public Controls::ComboBox
    {
    public:
        using Names = std::vector<std::wstring_view>;
    public:
        template<typename... Args>
        AutoPicker(const CreateParams&, const Names&, float fontSize, Args&&...);
    public:
        // The list index picked by hand, or none while Auto is picked.
        [[nodiscard]] std::optional<std::size_t> pickedIndex() const;
    protected:
        template<typename Entry>
        [[nodiscard]] static Names namesOf(const std::vector<Entry>& entries);

        template<typename Entry>
        [[nodiscard]] std::optional<Entry> pickedEntry(const std::vector<Entry>& entries) const;

        // An empty name leaves the button labelled Auto. See Controls#detectlanguageevent
        void setDetectedName(std::wstring_view);
        void adjustMainText(AdjustTextEvent&) const override;
    private:
        [[nodiscard]] bool isAuto() const;
        // Auto, then the names, every item at the size given.
        [[nodiscard]] static Controls::TextItems itemsFor(const Names&, float fontSize);
        [[nodiscard]] static Text itemText(std::wstring_view name, float fontSize);
    private:
        static constexpr std::size_t k_autoItemIndex = 0;
        static constexpr std::wstring_view k_autoSuffix = L" (Auto)";
    private:
        float m_fontSize;
        std::wstring m_detectedName{};
    };


//-----------------------------------------------------------------------------


    template<typename Entry>
    AutoPicker::Names AutoPicker::namesOf(const std::vector<Entry>& entries)
    {
        Names names{};
        names.reserve(entries.size());
        for (const Entry& entry : entries)
            names.push_back(entry.name);
        return names;
    }

    template<typename Entry>
    std::optional<Entry> AutoPicker::pickedEntry(const std::vector<Entry>& entries) const
    {
        const std::optional<std::size_t> picked = pickedIndex();
        if (!picked)
            return std::nullopt;
        return entries[*picked];
    }

    template<typename... Args>
    AutoPicker::AutoPicker(const CreateParams& params, const Names& names, const float fontSize,
        Args&&... args)
        :
        ComboBox{
            params,
            itemsFor(names, fontSize),
            ItemIndex{ k_autoItemIndex },
            std::forward<Args>(args)...
        },
        m_fontSize{ fontSize }
    {
    }
}
