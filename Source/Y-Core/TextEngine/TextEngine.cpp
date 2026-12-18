module ClaFi.Core.TextEngine;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.TextEngine.Layout;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.StdLib;

namespace ClaFi
{
    std::optional<TextLink> TextEngine::linkAt(const FormContext& context, const Text& text,
        const FloatRect& bounds, const TextAnchor anchor, const FloatPoint point, const bool wrap,
        const TextFormat* format)
    {
        const MaxSize size = bounds.dimensions();
        const ScaledSize drawn = measureText(context, text, size, false, wrap, format);
        const FloatPoint origin = anchoredOrigin(bounds, drawn, anchor);
        const std::optional<LinkHit> hit = linkAt(context, text, size, point - origin, wrap, format);
        if (!hit)
            return std::nullopt;
        return TextLink{ std::wstring{ hit->link.value }, hit->link.range };
    }
}
