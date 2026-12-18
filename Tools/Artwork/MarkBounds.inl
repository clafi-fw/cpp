        struct Extent
        {
            float left{};
            float top{};
            float width{};
            float height{};
        };

        constexpr Extent k_markBox{ .left = 0.033f, .top = 0.055f, .width = 0.936f, .height = 0.8834f };

        Matrix3x2 fitTo(const FloatRect& bounds)
        {
            return Matrix3x2::FromExtent({ k_markBox.left, k_markBox.top },
                { k_markBox.width, k_markBox.height }, bounds);
        }
