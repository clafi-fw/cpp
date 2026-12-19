        constexpr FloatPoint k_markOrigin{ 0.033f, 0.055f };
        constexpr FloatSize k_markSize{ 0.936f, 0.8834f };

        Matrix3x2 fitTo(const FloatRect& bounds)
        {
            return Matrix3x2::FromExtent(k_markOrigin, k_markSize, bounds);
        }
