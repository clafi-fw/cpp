        // The fill covers the inner half of both strokes.
        void drawMarkOutline(Canvas& canvas, const PixelPath& path, const Matrix3x2& transform)
        {
            constexpr Color k_edgeColor{ 0xFFF4F5F8 };
            constexpr Color k_keylineColor{ 0xFF3A3A44 };
            constexpr float k_edgeWidth{ 0.020f };
            constexpr float k_keylineWidth{ 0.020f };
            constexpr float k_edgeStroke = (k_keylineWidth + k_edgeWidth) * 2.0f;
            constexpr float k_keylineStroke = k_keylineWidth * 2.0f;
            canvas.drawPath(path, { PathDrawLayer::Stroke(k_edgeColor, k_edgeStroke) }, &transform);
            canvas.drawPath(path, { PathDrawLayer::Stroke(k_keylineColor, k_keylineStroke) }, &transform);
        }
