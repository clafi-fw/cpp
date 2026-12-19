module ClaFi.Core.TextEngine.Types;

import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi
{
    std::wstring TextLineColumn::readout() const
    {
        return std::format(L"Ln {}, Col {}", line, column);
    }

    bool EditProps::hasCaret() const
    {
        return selRange.start != k_maxSize;
    }

    TextLink TextLink::FromSpan(const LinkSpan& link)
    {
        return { std::wstring{ link.value }, link.range };
    }

    LineFade LineFade::at(const std::span<const LineFade> fades, const float baseline,
        const bool lifted)
    {
        for (const LineFade& fade : fades)
        {
            if (std::abs(fade.baseline - baseline) < 0.5f)
            {
                return { baseline, fade.overrun, fade.joined || lifted };
            }
        }
        return { baseline, 0.0f, lifted };
    }

    Graphics::Brush LineFade::brush(Color color, const float right, const float fadeWidth) const
    {
        constexpr float k_joinedOpacity = 0.6f;
        if (joined)
        {
            color = color.faded(k_joinedOpacity);
        }
        const float span = lineFadeSpan(overrun, fadeWidth);
        if (span == 0.0f)
        {
            return Graphics::SolidColor{ color };
        }
        return Graphics::LinearGradient::Simple({ right - span, 0.0f }, { right, 0.0f },
            color, color.withOpacity(0.0f));
    }
}
