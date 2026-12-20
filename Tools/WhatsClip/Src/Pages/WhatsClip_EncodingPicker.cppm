export module ClaFi.Tools.WhatsClip.EncodingPicker;

import ClaFi.Tools.WhatsClip.AutoPicker;
import ClaFi.Tools.WhatsClip.Encodings;

import ClaFi.Controls.ComboBox;

import ClaFi.Core.Foundation;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    // Auto and the list's encodings, the face on Auto reading the encoding the bytes were found
    // to be in.
    export class EncodingPicker : public AutoPicker
    {
    public:
        template<typename... Args>
        EncodingPicker(const CreateParams&, const EncodingList&, float fontSize, Args&&...);
    public:
        // The encoding picked by hand, or none while Auto is picked.
        [[nodiscard]] std::optional<EncodingEntry> manualEncoding() const;
        // The encoding Auto finds the bytes in, the face left as it stands.
        [[nodiscard]] std::optional<EncodingEntry> detect(std::wstring_view formatName,
            std::string_view bytes) const;
        // Auto displays the detected encoding. If none matches, it uses UTF-8.
        [[nodiscard]] DecodedText decode(std::wstring_view formatName, std::string_view bytes);
    private:
        const EncodingList& m_encodings;
    };


//-----------------------------------------------------------------------------


    template<typename... Args>
    EncodingPicker::EncodingPicker(const CreateParams& params, const EncodingList& encodings,
        const float fontSize, Args&&... args)
        :
        AutoPicker{ params, entryNames(encodings), fontSize, std::forward<Args>(args)... },
        m_encodings{ encodings }
    {
    }
}
