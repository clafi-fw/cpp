module;
#include "../System/EventBindings.h"
export module ClaFi.Core.DomEngine :Core;

export import ClaFi.Core.System.Serialization;

import ClaFi.Core.System.Events;
import ClaFi.StdLib;

namespace ClaFi::Dom
{
    export class Section;
    export class MultiTypeSequence;

    // What one node of a document is.
    export enum class DomNodeType
    {
        ScalarValue,
        CompositeValue,
        Section,
        Sequence,
        MultiTypeSequence
    };

    // Sections and composite values both hold children by name.
    export [[nodiscard]] constexpr bool isSectionLike(const DomNodeType type) noexcept
    {
        return type == DomNodeType::Section || type == DomNodeType::CompositeValue;
    }

    export struct StringViewHash
    {
        using is_transparent = void;
        [[nodiscard]] std::size_t operator()(std::wstring_view str) const noexcept
        {
            return std::hash<std::wstring_view>{}(str);
        }
    };

    export template <typename T>
        struct ScalarSerializer;

    export template <typename T>
        struct CompositeSerializer;

    template <typename T>
    concept HasNestedStorageType = requires
    {
        typename ScalarSerializer<std::decay_t<T>>::StorageType;
    };

    template <typename T, typename = void>
    struct DomStorageTypeImpl
    {
        using type = std::decay_t<T>;
    };

    template <HasNestedStorageType T>
    struct DomStorageTypeImpl<T, void>
    {
        using type = ScalarSerializer<std::decay_t<T>>::StorageType;
    };

    export template <typename T>
        using dom_storage_t = DomStorageTypeImpl<T>::type;

    export template <typename T>
        concept IsScalarValue = requires(const dom_storage_t<T>&v, std::wstring_view sv, dom_storage_t<T>&out)
    {
        { ScalarSerializer<dom_storage_t<T>>::toWString(v) } -> std::same_as<std::wstring>;
        { ScalarSerializer<dom_storage_t<T>>::fromWString(sv, out) } -> std::same_as<void>;
    };

    export template <typename T>
        concept IsSequenceValue = !IsScalarValue<T> && std::ranges::range<dom_storage_t<T>>;

    export template <typename T>
        concept IsCompositeValue = !std::is_same_v<dom_storage_t<T>, Section> && !IsScalarValue<T> && !IsSequenceValue<T>&& std::is_class_v<dom_storage_t<T>>;

    export template <typename ValueT> class Value;
    export template <typename ItemValueT> class Sequence;

    template <typename T>
    struct DomNodeResolver;

    template <typename T>
        requires std::is_same_v<T, Section>
    struct DomNodeResolver<T>
    {
        using type = Section;
    };

    template <typename T>
        requires (!std::is_same_v<T, Section> && (IsScalarValue<T> || IsCompositeValue<T>))
    struct DomNodeResolver<T>
    {
        using type = Value<T>;
    };

    template <IsSequenceValue T>
    struct DomNodeResolver<T>
    {
        using type = Sequence<std::ranges::range_value_t<dom_storage_t<T>>>;
    };

    export template <typename T>
        using dom_node_t = DomNodeResolver<T>::type;

    export class DomNodeBase;

    export class ChangeEvent : public EventOf<DomNodeBase>
    {
    public:
        explicit ChangeEvent(DomNodeBase& sender);
    };

    export class NestedChangeEvent : public EventOf<DomNodeBase>
    {
    public:
        explicit NestedChangeEvent(DomNodeBase& sender);
    };

    export class SchemaErrorEvent : public EventOf<DomNodeBase>
    {
    public:
        SchemaErrorEvent(DomNodeBase& sender, DomNodeBase& origin, std::wstring_view errorText);

        [[nodiscard]] DomNodeBase& origin() const { return m_origin; }
        [[nodiscard]] std::wstring_view errorText() const { return m_errorText; }

    private:
        DomNodeBase& m_origin;
        std::wstring m_errorText;
    };

    export class Transaction
    {
    public:
        explicit Transaction(DomNodeBase& node);
        ~Transaction();

        Transaction(const Transaction&) = delete;
        Transaction& operator=(const Transaction&) = delete;

        Transaction(Transaction&& other) noexcept;
        Transaction& operator=(Transaction&& other) noexcept;

    private:
        DomNodeBase* m_target;
    };

    export class DomNodeBase : public EventComponent
    {
        friend Transaction;

    public:
        DomNodeBase() = default;
        explicit DomNodeBase(DomNodeBase* parent);
        virtual ~DomNodeBase() = default;

        DomNodeBase(const DomNodeBase& other);
        DomNodeBase& operator=(const DomNodeBase& other);
        DomNodeBase(DomNodeBase&& other) noexcept;
        DomNodeBase& operator=(DomNodeBase&& other) noexcept;

    public:
        DECLARE_EVENT(ChangeEvent, OnChange, onChange)
        DECLARE_EVENT(NestedChangeEvent, OnNestedChange, onNestedChange)
    public:
        [[nodiscard]] virtual DomNodeType type() const noexcept = 0;
        virtual void assign(const DomNodeBase& source) = 0;
        virtual void merge(const DomNodeBase& source) = 0;
        [[nodiscard]] virtual std::unique_ptr<DomNodeBase> clone(DomNodeBase* parent) const = 0;

        [[nodiscard]] DomNodeBase* parent() const { return m_parent; }
        void setParent(DomNodeBase* parent) { m_parent = parent; }
        [[nodiscard]] DomNodeBase* root() noexcept;
        virtual void forEachChild(const std::function<void(DomNodeBase&)>&) {}

        void emitSchemaError(DomNodeBase& origin, std::wstring_view errorText);

        virtual const DomNodeBase& operator/(std::wstring_view key) const;
        virtual DomNodeBase& operator/(std::wstring_view key);

        template <typename T>
        dom_storage_t<T> get() const;

        template <typename T>
        void getTo(T& out) const;

        template <typename T>
        void set(T&& value);

        template <typename T>
        [[nodiscard]] T& as() { return static_cast<T&>(*this); }

        template <typename T>
        [[nodiscard]] const T& as() const { return static_cast<const T&>(*this); }

        void deleteSelf();

        // Called by a child's deleteSelf() on its parent. Default throws —
        // schema-driven containers (Section, CompositeValue) can't have
        // fields removed. SequenceBase overrides this to actually remove
        // the child, since sequences are the one node kind where deletion
        // makes sense.
        virtual void removeChild(DomNodeBase* child);

        void emitChange();
        [[nodiscard]] Transaction startTransaction();
        [[nodiscard]] bool inTransaction() const noexcept;

    private:
        [[nodiscard]] virtual std::size_t storageId() const noexcept { return 0; }

        template<typename Storage, typename Node>
        [[nodiscard]] static auto checkedNode(Node& node, std::wstring_view error);

        void incrementTransactionDepth() noexcept { m_transactionDepth++; }
        void decrementTransactionDepth() noexcept;
        void bubbleNestedChange();
        void flushNestedChanges(bool isBoundary);

    private:
        DomNodeBase* m_parent{};
        std::uint32_t m_transactionDepth{ 0 };
        bool m_pendingNestedChange{ false };
    };

    export class ScalarValueBase : public DomNodeBase
    {
    public:
        using DomNodeBase::DomNodeBase;

        ScalarValueBase(const ScalarValueBase& other) = default;
        ScalarValueBase& operator=(const ScalarValueBase& other) = default;
        ScalarValueBase(ScalarValueBase&& other) noexcept = default;
        ScalarValueBase& operator=(ScalarValueBase&& other) noexcept = default;

        [[nodiscard]] DomNodeType type() const noexcept final { return DomNodeType::ScalarValue; }

        // Whether this field stores a string, independent of its current value.
        [[nodiscard]] virtual bool isString() const noexcept = 0;
        // Whether the raw value represents a Boolean or a finite number in a typed format.
        [[nodiscard]] virtual bool isNumberOrBoolean() const noexcept = 0;
        virtual void setFromRaw(std::wstring_view raw) = 0;
        [[nodiscard]] virtual std::wstring getAsRaw() const = 0;

        void assign(const DomNodeBase& source) override;
        void merge(const DomNodeBase& source) override;
    };

    // Section moved to ClaFi.Core.Dom.Classes:Section

    // SequenceBase moved to ClaFi.Core.Dom.Classes:Sequence

    // Value<T> (both the scalar/ScalarValueBase and composite/Section
    // specializations) moved to ClaFi.Core.Dom.Classes:Value

    // Sequence<ItemValueT> moved to ClaFi.Core.Dom.Classes:Sequence

    // StructSerializerUtils and CompositeSerializer moved to
    // ClaFi.Core.Dom.Classes:Serialization
}

// =========================================================================
// **Implementations**
// =========================================================================

namespace ClaFi::Dom
{
    // --- ChangeEvent ---

    ChangeEvent::ChangeEvent(DomNodeBase& sender)
        :
        EventOf<DomNodeBase>{ sender }
    {
    }

    // --- NestedChangeEvent ---

    NestedChangeEvent::NestedChangeEvent(DomNodeBase& sender)
        :
        EventOf<DomNodeBase>{ sender }
    {
    }

    // --- SchemaErrorEvent ---

    SchemaErrorEvent::SchemaErrorEvent(DomNodeBase& sender, DomNodeBase& origin, std::wstring_view errorText)
        :
        EventOf<DomNodeBase>{ sender },
        m_origin{ origin },
        m_errorText{ errorText }
    {
    }

    // --- Transaction ---

    Transaction::Transaction(DomNodeBase& node)
        :
        m_target{ &node }
    {
        m_target->incrementTransactionDepth();
    }

    Transaction::~Transaction()
    {
        if (m_target)
        {
            m_target->decrementTransactionDepth();
        }
    }

    Transaction::Transaction(Transaction&& other) noexcept
        :
        m_target{ other.m_target }
    {
        other.m_target = nullptr;
    }

    Transaction& Transaction::operator=(Transaction&& other) noexcept
    {
        if (this != &other)
        {
            if (m_target)
            {
                m_target->decrementTransactionDepth();
            }
            m_target = other.m_target;
            other.m_target = nullptr;
        }
        return *this;
    }

    // --- NodeBase ---

    DomNodeBase::DomNodeBase(DomNodeBase* parent)
        :
        m_parent{ parent }
    {
    }

    // *** Copy/move operators and ctors below drop other intentionally
    // - only events ids and subscribers are there, which are not needed in the new node
    // and the actual data is handled correctly in derived classes

    DomNodeBase::DomNodeBase(const DomNodeBase&)
        :
        EventComponent{}
    {
        // *** see comment above
    }

    DomNodeBase& DomNodeBase::operator=(const DomNodeBase&)
    {
        // *** see comment above
        return *this;
    }

    DomNodeBase::DomNodeBase(DomNodeBase&&) noexcept
        :
        EventComponent{}
    {
        // *** see comment above
    }

    DomNodeBase& DomNodeBase::operator=(DomNodeBase&&) noexcept
    {
        // *** see comment above
        return *this;
    }

    DomNodeBase* DomNodeBase::root() noexcept
    {
        DomNodeBase* current = this;
        while (current->m_parent)
        {
            current = current->m_parent;
        }
        return current;
    }

    void DomNodeBase::emitSchemaError(DomNodeBase& origin, std::wstring_view errorText)
    {
        SchemaErrorEvent event = SchemaErrorEvent{ *this, origin, errorText };
        this->emitEvent(event);
        if (!event.propagationStopped() && m_parent)
        {
            m_parent->emitSchemaError(origin, errorText);
        }
    }

    // Section (and Value<CompositeValue>, which inherits it) already override
    // operator/ virtually — see :Section and the Value<CompositeValue>
    // inheritance in :Value. Any node whose type() is Section or
    // CompositeValue is therefore guaranteed to **be** one of those, and a call
    // to operator/ on it dispatches straight to that override, never
    // reaching this base body. So this body only ever runs for node kinds that
    // don't support path traversal, and for those it should simply refuse.
    const DomNodeBase& DomNodeBase::operator/(std::wstring_view /*key*/) const
    {
        throw std::runtime_error("Dom: Cannot traverse path through a non-composite node.");
    }

    DomNodeBase& DomNodeBase::operator/(std::wstring_view /*key*/)
    {
        throw std::runtime_error("Dom: Cannot traverse path through a non-composite node.");
    }
    template<typename Storage, typename Node>
    auto DomNodeBase::checkedNode(Node& node, const std::wstring_view error)
    {
        using Expected = dom_node_t<Storage>;
        using Target = std::conditional_t<std::is_const_v<Node>, const Expected, Expected>;
        if constexpr (std::same_as<Storage, Section>)
        {
            if (isSectionLike(node.type()))
                return static_cast<Target*>(&node);
        }
        else if (node.storageId() == ClaFi::detail::typeId<Expected>())
        {
            return static_cast<Target*>(&node);
        }

        auto& source = const_cast<DomNodeBase&>(node);
        source.emitSchemaError(source, error);
        return static_cast<Target*>(nullptr);
    }

    template<typename T>
    dom_storage_t<T> DomNodeBase::get() const
    {
        using Storage = dom_storage_t<T>;
        const auto* node = checkedNode<Storage>(*this,
            L"Schema mismatch: Cannot extract requested type using get().");
        if (!node)
            return {};
        if constexpr (std::same_as<Storage, Section>)
        {
            Storage result{ nullptr };
            result.assign(*node);
            return result;
        }
        else if constexpr (IsSequenceValue<Storage>)
        {
            Storage result{};
            node->getTo(result);
            return result;
        }
        else
        {
            return node->get();
        }
    }

    template<typename T>
    void DomNodeBase::getTo(T& out) const
    {
        using Storage = dom_storage_t<T>;
        const auto* node = checkedNode<Storage>(*this,
            L"Schema mismatch: Cannot extract requested type using getTo().");
        if (!node)
            return;
        if constexpr (std::same_as<Storage, Section>)
            out.assign(*node);
        else
            node->getTo(out);
    }

    template<typename T>
    void DomNodeBase::set(T&& value)
    {
        using Storage = dom_storage_t<T>;
        auto* node = checkedNode<Storage>(*this, L"Schema mismatch: Cannot set value. Type mismatch.");
        if (!node)
            return;
        if constexpr (std::same_as<Storage, Section>)
            node->assign(std::forward<T>(value));
        else
            node->set(std::forward<T>(value));
    }

    void DomNodeBase::deleteSelf()
    {
        if (!m_parent)
            return;
        m_parent->removeChild(this);
    }

    void DomNodeBase::removeChild(DomNodeBase*)
    {
        // deleting a field from a schema-driven container makes no sense:
        throw std::logic_error(
            "Dom: Cannot delete a node that belongs to a Section or CompositeValue. "
            "Schema-driven fields are static."
        );
    }


    void DomNodeBase::emitChange()
    {
        ChangeEvent event = ChangeEvent{ *this };
        this->emitEvent(event);

        if (!event.propagationStopped() && m_parent)
        {
            m_parent->bubbleNestedChange();
        }
    }

    Transaction DomNodeBase::startTransaction()
    {
        return Transaction{ *this };
    }

    bool DomNodeBase::inTransaction() const noexcept
    {
        const DomNodeBase* current = this;
        while (current)
        {
            if (current->m_transactionDepth > 0)
            {
                return true;
            }
            current = current->m_parent;
        }
        return false;
    }

    void DomNodeBase::decrementTransactionDepth() noexcept
    {
        if (m_transactionDepth == 0)
        {
            return;
        }

        m_transactionDepth--;
        if (m_transactionDepth == 0)
        {
            if (!inTransaction() && m_pendingNestedChange)
            {
                this->flushNestedChanges(true);
            }
        }
    }

    void DomNodeBase::bubbleNestedChange()
    {
        if (m_transactionDepth > 0)
        {
            m_pendingNestedChange = true;
            return;
        }

        if (inTransaction())
        {
            m_pendingNestedChange = true;
            if (m_parent)
            {
                m_parent->bubbleNestedChange();
            }
            return;
        }

        m_pendingNestedChange = false;
        emitEvent<NestedChangeEvent>(*this);

        if (m_parent)
        {
            m_parent->bubbleNestedChange();
        }
    }

    void DomNodeBase::flushNestedChanges(bool isBoundary)
    {
        if (!m_pendingNestedChange)
        {
            return;
        }

        forEachChild([](DomNodeBase& child)
            {
                child.flushNestedChanges(false);
            });

        m_pendingNestedChange = false;
        NestedChangeEvent event = NestedChangeEvent{ *this };
        this->emitEvent(event);

        if (isBoundary && m_parent && !event.propagationStopped())
        {
            m_parent->bubbleNestedChange();
        }
    }

    // --- ScalarValueBase ---

    void ScalarValueBase::assign(const DomNodeBase& source)
    {
        if (source.type() == DomNodeType::ScalarValue)
        {
            setFromRaw(static_cast<const ScalarValueBase&>(source).getAsRaw());
        }
    }

    void ScalarValueBase::merge(const DomNodeBase& source)
    {
        assign(source);
    }

    // Section implementations moved to ClaFi.Core.Dom.Classes:Section

    // SequenceBase implementations moved to ClaFi.Core.Dom.Classes:Sequence

    // --- CompositeSerializer ---
    // Implementations moved to ClaFi.Core.Dom.Classes:Serialization
}
