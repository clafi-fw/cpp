export module ClaFi.Core.Dom_UiSerializers;

export import ClaFi.Core.Dom_StdSerializers;

import ClaFi.Core.DomEngine;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Serialization;
import ClaFi.StdLib;

namespace ClaFi::Dom
{
    // A color as ClaFi writes it for ClaFi to read back. See Dom#scalarserializer-color
    template <>
    struct ScalarSerializer<Color>
    {
        [[nodiscard]] static std::wstring toWString(const Color&);
        [[nodiscard]] static std::optional<Color> parse(std::wstring_view str);
        static void fromWString(std::wstring_view str, Color&);
    };
}

namespace ClaFi
{
    export constexpr auto serializedFields(const Hsl&)
    {
        return std::make_tuple(
            SerializedField{ L"Hue", &Hsl::hue },
            SerializedField{ L"Saturation", &Hsl::saturation },
            SerializedField{ L"Lightness", &Hsl::lightness },
            SerializedField{ L"Opacity", &Hsl::opacity }
        );
    }
}
