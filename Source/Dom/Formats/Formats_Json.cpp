module ClaFi.Dom.Formats.Json;

import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.DomEngine;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::Dom::FileFormat
{
    namespace
    {
        struct InvalidJson {};

        [[nodiscard]] char16_t readHexUnit(std::wstring_view& text)
        {
            if (text.size() < 4)
                throw InvalidJson{};
            unsigned unit = 0;
            for (const wchar_t ch : text.substr(0, 4))
            {
                const int digit = hexDigit(ch);
                if (digit < 0)
                    throw InvalidJson{};
                unit = unit * 16 + static_cast<unsigned>(digit);
            }
            text.remove_prefix(4);
            return static_cast<char16_t>(unit);
        }

        // A second escape belongs to the first only when the two form a surrogate pair.
        [[nodiscard]] char32_t readUnicodeEscape(std::wstring_view& text)
        {
            const char16_t first = readHexUnit(text);
            if (isHighSurrogate(first) && text.starts_with(L"\\u"))
            {
                std::wstring_view next = text.substr(2);
                const WideCharacter pair = readUtf16Character(first, readHexUnit(next));
                if (pair.length == 2)
                    text = next;
                return pair.codePoint;
            }
            return readUtf16Character(first).codePoint;
        }

        void skipSpace(std::wstring_view& text)
        {
            while (!text.empty())
            {
                const wchar_t ch = text.front();
                if (ch != L' ' && ch != L'\t' && ch != L'\n' && ch != L'\r')
                    break;
                text.remove_prefix(1);
            }
        }

        bool take(std::wstring_view& text, const wchar_t ch)
        {
            if (!text.starts_with(ch))
                return false;
            text.remove_prefix(1);
            return true;
        }

        void require(std::wstring_view& text, const wchar_t ch)
        {
            if (!take(text, ch))
                throw InvalidJson{};
        }

        [[nodiscard]] std::wstring parseString(std::wstring_view& s)
        {
            require(s, L'"');

            std::wstring result;
            while (!s.empty())
            {
                const wchar_t ch = s.front();
                s.remove_prefix(1);
                if (ch == L'"')
                    return result;
                if (ch < L' ')
                    throw InvalidJson{};
                if (ch != L'\\')
                {
                    result += ch;
                    continue;
                }

                if (s.empty())
                    throw InvalidJson{};
                const wchar_t escaped = s.front();
                s.remove_prefix(1);
                switch (escaped)
                {
                    case L'"':
                    case L'\\':
                    case L'/':
                        result += escaped;
                        break;
                    case L'b':
                        result += L'\b';
                        break;
                    case L'f':
                        result += L'\f';
                        break;
                    case L'n':
                        result += L'\n';
                        break;
                    case L'r':
                        result += L'\r';
                        break;
                    case L't':
                        result += L'\t';
                        break;
                    case L'u':
                        appendCodePoint(result, readUnicodeEscape(s));
                        break;
                    default:
                        throw InvalidJson{};
                }
            }
            throw InvalidJson{};
        }

        void digits(std::wstring_view& text)
        {
            if (text.empty() || !asciiDigit(text.front()))
                throw InvalidJson{};
            do
            {
                text.remove_prefix(1);
            } while (!text.empty() && asciiDigit(text.front()));
        }

        [[nodiscard]] std::wstring_view parsePrimitive(std::wstring_view& text)
        {
            const std::wstring_view start = text;
            if (text.starts_with(L"true") || text.starts_with(L"null"))
                text.remove_prefix(4);
            else if (text.starts_with(L"false"))
                text.remove_prefix(5);
            else
            {
                take(text, L'-');
                if (!take(text, L'0'))
                    digits(text);
                if (take(text, L'.'))
                    digits(text);
                if (take(text, L'e') || take(text, L'E'))
                {
                    if (!take(text, L'+'))
                        take(text, L'-');
                    digits(text);
                }
            }
            return start.substr(0, start.size() - text.size());
        }

        template<typename ReadItem>
        void readItems(std::wstring_view& text, const wchar_t close, ReadItem readItem)
        {
            text.remove_prefix(1);
            skipSpace(text);
            if (take(text, close))
                return;
            for (;;)
            {
                readItem();
                skipSpace(text);
                if (take(text, close))
                    return;
                require(text, L',');
                skipSpace(text);
            }
        }

        enum class Schema
        {
            Document,
            Projection
        };

        // Bound recursion even when skipping members outside the schema.
        constexpr unsigned k_maxDepth = 256;

        class JsonReader
        {
        public:
            JsonReader(std::wstring_view text, Schema schema)
                :
                m_text{ text },
                m_schema{ schema }
            {
            }

            void read(DomNodeBase& root, const wchar_t opening, std::wistream& stream)
            {
                try
                {
                    skipSpace(m_text);
                    if (!m_text.starts_with(opening))
                        throw InvalidJson{};
                    readValue(&root, 0);
                    skipSpace(m_text);
                    if (!m_text.empty())
                        throw InvalidJson{};
                }
                catch (const InvalidJson&)
                {
                    stream.setstate(std::ios::failbit);
                }
            }

        private:
            void mismatch(DomNodeBase& node) const
            {
                node.emitSchemaError(node, L"Schema mismatch: Unexpected JSON value type.");
                if (m_schema == Schema::Projection)
                    throw InvalidJson{};
            }

            void readValue(DomNodeBase* target, const unsigned depth)
            {
                if (m_text.empty() || depth > k_maxDepth)
                    throw InvalidJson{};
                if (m_text.starts_with(L'{'))
                {
                    Section* section = nullptr;
                    if (target && isSectionLike(target->type()))
                        section = static_cast<Section*>(target);
                    else if (target)
                        mismatch(*target);
                    readObject(section, nullptr, depth);
                }
                else if (m_text.starts_with(L'['))
                    readArray(target, depth);
                else
                    readScalar(target);
            }

            void readObject(Section* section, MultiTypeSequence* list, const unsigned depth)
            {
                readItems(m_text, L'}', [&]() {
                    const std::wstring key = parseString(m_text);
                    skipSpace(m_text);
                    require(m_text, L':');
                    skipSpace(m_text);
                    DomNodeBase* item = nullptr;
                    if (section)
                    {
                        item = section->child(key);
                        if (!item && m_schema == Schema::Document)
                            section->emitSchemaError(*section, L"Schema mismatch: Unknown JSON object key.");
                    }
                    else if (list)
                    {
                        item = list->add(key);
                        if (!item)
                            list->emitSchemaError(*list, L"Schema mismatch: No blueprint for the item's name.");
                    }
                    readValue(item, depth + 1);
                });
            }

            void readArray(DomNodeBase* target, const unsigned depth)
            {
                SequenceBase* sequence = nullptr;
                MultiTypeSequence* list = nullptr;
                if (target && target->type() == DomNodeType::Sequence)
                {
                    sequence = static_cast<SequenceBase*>(target);
                    sequence->clear();
                }
                else if (target && target->type() == DomNodeType::MultiTypeSequence)
                {
                    list = static_cast<MultiTypeSequence*>(target);
                    list->clear();
                }
                else if (target)
                    mismatch(*target);
                readItems(m_text, L']', [&]() {
                    // The keys of a named sequence's wrapper object are the item names.
                    if (list && m_text.starts_with(L'{'))
                        readObject(nullptr, list, depth + 1);
                    else
                    {
                        if (list)
                            mismatch(*list);
                        readValue(sequence ? &sequence->addNode() : nullptr, depth + 1);
                    }
                });
            }

            void readScalar(DomNodeBase* target)
            {
                const bool quoted = m_text.starts_with(L'"');
                const std::wstring string = quoted ? parseString(m_text) : std::wstring{};
                const std::wstring_view raw = quoted ? std::wstring_view{ string } : parsePrimitive(m_text);
                if (!target)
                    return;
                if (target->type() != DomNodeType::ScalarValue)
                {
                    mismatch(*target);
                    return;
                }
                ScalarValueBase& scalar = static_cast<ScalarValueBase&>(*target);
                if (m_schema == Schema::Projection && !quoted && scalar.isString())
                    mismatch(scalar);
                else
                    scalar.setFromRaw(raw);
            }

        private:
            std::wstring_view m_text;
            Schema m_schema;
        };
    }

    void Json::loadSectionFromStream(Section& section, std::wistream& stream) const
    {
        const std::wstring content = readStream(stream);
        JsonReader{ content, Schema::Document }.read(section, L'{', stream);
    }

    void Json::loadSequenceFromStream(SequenceBase& sequence, std::wistream& stream) const
    {
        const std::wstring content = readStream(stream);
        JsonReader{ content, Schema::Projection }.read(sequence, L'[', stream);
    }

    void Json::saveSectionToStream(const Section& section, std::wostream& stream) const
    {
        saveNode(stream, section, 0);
        stream << L"\n";
    }

    void Json::saveNode(std::wostream& stream, const DomNodeBase& node, std::size_t indent) const
    {
        if (node.type() == DomNodeType::ScalarValue)
        {
            const auto& scalar = static_cast<const ScalarValueBase&>(node);
            const std::wstring raw = scalar.getAsRaw();
            if (scalar.isNumberOrBoolean())
                stream << raw;
            else
                stream << escapeString(raw);
        }
        else if (isSectionLike(node.type()))
        {
            stream << L"{\n";
            auto& sec = static_cast<const Section&>(node);
            auto keys = sec.getKeys();

            for (std::size_t i = 0; i < keys.size(); ++i)
            {
                writeIndent(stream, L' ', indent);
                stream << L"  " << escapeString(keys[i]) << L": ";
                saveNode(stream, *sec.child(keys[i]), indent + 2);

                if (i < keys.size() - 1)
                {
                    stream << L",";
                }
                stream << L"\n";
            }

            writeIndent(stream, L' ', indent);
            stream << L"}";
        }
        else if (node.type() == DomNodeType::MultiTypeSequence)
        {
            // An array of one-member objects, since an object's own members keep no order.
            stream << L"[\n";
            const MultiTypeSequence& list = static_cast<const MultiTypeSequence&>(node);
            const MultiTypeSequence::Items& items = list.items();
            for (std::size_t i = 0; i < items.size(); ++i)
            {
                writeIndent(stream, L' ', indent);
                stream << L"  { " << escapeString(items[i].name) << L": ";
                saveNode(stream, *items[i].node, indent + 2);
                stream << L" }";
                if (i < items.size() - 1)
                {
                    stream << L",";
                }
                stream << L"\n";
            }
            writeIndent(stream, L' ', indent);
            stream << L"]";
        }
        else if (node.type() == DomNodeType::Sequence)
        {
            stream << L"[\n";
            auto& seq = static_cast<const SequenceBase&>(node);

            for (std::size_t i = 0; i < seq.size(); ++i)
            {
                writeIndent(stream, L' ', indent);
                stream << L"  ";
                saveNode(stream, *seq.child(i), indent + 2);

                if (i < seq.size() - 1)
                {
                    stream << L",";
                }
                stream << L"\n";
            }

            writeIndent(stream, L' ', indent);
            stream << L"]";
        }
    }

    std::wstring Json::escapeString(std::wstring_view sv)
    {
        std::wstring res = L"\"";
        for (wchar_t c : sv)
        {
            if (c == L'"')
            {
                res += L"\\\"";
            }
            else if (c == L'\\')
            {
                res += L"\\\\";
            }
            else if (c == L'\b')
            {
                res += L"\\b";
            }
            else if (c == L'\f')
            {
                res += L"\\f";
            }
            else if (c == L'\n')
            {
                res += L"\\n";
            }
            else if (c == L'\t')
            {
                res += L"\\t";
            }
            else if (c == L'\r')
            {
                res += L"\\r";
            }
            else if (c < L' ')
            {
                res += L"\\u";
                writeHexDigits(c, 4, HexCase::Lower, res);
            }
            else
            {
                res += c;
            }
        }
        res += L"\"";
        return res;
    }
}
