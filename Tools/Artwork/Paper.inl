using Corners = std::array<FloatPoint, 4>;

struct Leaf
{
    float left{};
    float top{};
    float right{};
    float bottom{};
    float radius{};
    Corners offsets{};
};

constexpr Leaf k_backLeaf{
    .left = 0.05f,
    .top = 0.07f,
    .right = 0.55f,
    .bottom = 0.75f,
    .radius = 0.085f,
    .offsets = { FloatPoint{ 0.008f, -0.005f }, FloatPoint{ -0.006f, 0.008f },
                 FloatPoint{ 0.005f, 0.006f }, FloatPoint{ -0.007f, -0.004f } }
};

constexpr Leaf k_frontLeaf{
    .left = 0.40f,
    .top = 0.27f,
    .right = 0.95f,
    .bottom = 0.90f,
    .radius = 0.095f,
    .offsets = { FloatPoint{ -0.007f, 0.006f }, FloatPoint{ 0.009f, -0.005f },
                 FloatPoint{ -0.005f, -0.008f }, FloatPoint{ 0.006f, 0.005f } }
};

Corners cornersOf(const Leaf& leaf)
{
    const Corners base = {
        FloatPoint{ leaf.left, leaf.top },
        FloatPoint{ leaf.right, leaf.top },
        FloatPoint{ leaf.right, leaf.bottom },
        FloatPoint{ leaf.left, leaf.bottom }
    };

    Corners result = {};
    for (std::size_t index = 0; index < base.size(); ++index)
    {
        result[index] = base[index] + leaf.offsets[index];
    }

    return result;
}
