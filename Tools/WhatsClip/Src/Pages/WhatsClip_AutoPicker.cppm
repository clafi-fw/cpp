export module ClaFi.Tools.WhatsClip.AutoPicker;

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
        using EntryNames = std::vector<std::wstring_view>;
    public:
        template<typename... Args>
        AutoPicker(const CreateParams&, const EntryNames&, float fontSize, Args&&...);
    public:
        // Index in the supplied entries, excluding the Auto item. Empty in Auto mode.
        [[nodiscard]] std::optional<std::size_t> manualEntryIndex() const;
    protected:
        template<typename Entry>
        [[nodiscard]] static EntryNames entryNames(const std::vector<Entry>& entries);

        template<typename Entry>
        [[nodiscard]] std::optional<Entry> manualEntry(const std::vector<Entry>& entries) const;

        // An empty name leaves the button labelled Auto. See Controls#detectlanguageevent
        void setDetectedName(std::wstring_view);
        void adjustMainText(AdjustTextEvent&) const override;
    private:
        [[nodiscard]] bool usesAutoDetection() const;
        // Auto, then the names, every item at the size given.
        [[nodiscard]] static Controls::TextItems itemsWithAuto(const EntryNames&, float fontSize);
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
    AutoPicker::EntryNames AutoPicker::entryNames(const std::vector<Entry>& entries)
    {
        EntryNames names{};
        names.reserve(entries.size());
        for (const Entry& entry : entries)
            names.push_back(entry.name);
        return names;
    }

    template<typename Entry>
    std::optional<Entry> AutoPicker::manualEntry(const std::vector<Entry>& entries) const
    {
        const std::optional<std::size_t> entryIndex = manualEntryIndex();
        if (!entryIndex)
            return std::nullopt;
        return entries[*entryIndex];
    }

    template<typename... Args>
    AutoPicker::AutoPicker(const CreateParams& params, const EntryNames& names, const float fontSize,
        Args&&... args)
        :
        ComboBox{
            params,
            itemsWithAuto(names, fontSize),
            SelectedItemIndex{ k_autoItemIndex },
            std::forward<Args>(args)...
        },
        m_fontSize{ fontSize }
    {
    }
}
