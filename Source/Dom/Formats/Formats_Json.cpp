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
    }

    void Json::loadSectionFromStream(Section& section, std::wistream& stream) const
    {
        const std::wstring content = readStream(stream);

        std::wstring_view view = content;
        skipWhitespace(view);

        if (view.empty() || view.front() != L'{')
        {
            return;
        }

        try
        {
            parseValue(view, &section);
        }
        catch (const InvalidJson&)
        {
            stream.setstate(std::ios::failbit);
        }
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

    void Json::parseValue(std::wstring_view& s, DomNodeBase* target)
    {
        skipWhitespace(s);
        if (s.empty())
        {
            return;
        }

        if (s.front() == L'{')
        {
            s.remove_prefix(1);
            skipWhitespace(s);

            Section* sec = nullptr;
            if (target && isSectionLike(target->type()))
            {
                sec = static_cast<Section*>(target);
            }

            while (!s.empty() && s.front() != L'}')
            {
                std::wstring key = parseString(s);
                match(s, L':');

                DomNodeBase* childPtr = sec ? sec->child(key) : nullptr;
                if (sec && !childPtr)
                {
                    sec->emitSchemaError(*sec, L"Schema mismatch: Unknown JSON object key.");
                }

                parseValue(s, childPtr);
                match(s, L',');
                skipWhitespace(s);
            }
            match(s, L'}');
        }
        else if (s.front() == L'[' && target && target->type() == DomNodeType::MultiTypeSequence)
        {
            // Each element is an object whose members are items, in the order written.
            s.remove_prefix(1);
            skipWhitespace(s);

            MultiTypeSequence* list = static_cast<MultiTypeSequence*>(target);
            list->clear();
            while (!s.empty() && s.front() != L']')
            {
                if (!match(s, L'{'))
                {
                    list->emitSchemaError(*list, L"Schema mismatch: JSON expected an object for a named item.");
                    parseValue(s, nullptr);
                    match(s, L',');
                    skipWhitespace(s);
                    continue;
                }
                skipWhitespace(s);
                while (!s.empty() && s.front() != L'}')
                {
                    std::wstring name = parseString(s);
                    match(s, L':');

                    DomNodeBase* item = list->add(name);
                    if (!item)
                    {
                        list->emitSchemaError(*list, L"Schema mismatch: No blueprint for the item's name.");
                    }

                    parseValue(s, item);
                    match(s, L',');
                    skipWhitespace(s);
                }
                match(s, L'}');
                match(s, L',');
                skipWhitespace(s);
            }
            match(s, L']');
        }
        else if (s.front() == L'[')
        {
            s.remove_prefix(1);
            skipWhitespace(s);

            SequenceBase* seq = nullptr;
            if (target && target->type() == DomNodeType::Sequence)
            {
                seq = static_cast<SequenceBase*>(target);
            }

            if (seq)
            {
                seq->clear();
            }

            while (!s.empty() && s.front() != L']')
            {
                DomNodeBase* child = seq ? &seq->addNode() : nullptr;
                parseValue(s, child);
                match(s, L',');
                skipWhitespace(s);
            }
            match(s, L']');
        }
        else if (s.front() == L'"')
        {
            std::wstring val = parseString(s);
            if (target)
            {
                if (target->type() == DomNodeType::ScalarValue)
                {
                    static_cast<ScalarValueBase*>(target)->setFromRaw(val);
                }
                else
                {
                    target->emitSchemaError(*target, L"Schema mismatch: JSON expected composite structure, string found.");
                }
            }
        }
        else
        {
            std::wstring val = parsePrimitive(s);
            if (target)
            {
                if (target->type() == DomNodeType::ScalarValue)
                {
                    static_cast<ScalarValueBase*>(target)->setFromRaw(val);
                }
                else
                {
                    target->emitSchemaError(*target, L"Schema mismatch: JSON expected composite structure, primitive found.");
                }
            }
        }
    }

    std::wstring Json::parseString(std::wstring_view& s)
    {
        if (!match(s, L'"'))
            throw InvalidJson{};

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

    std::wstring Json::parsePrimitive(std::wstring_view& s)
    {
        std::wstring res = std::wstring{};
        while (!s.empty() && !std::iswspace(s.front()) && s.front() != L',' && s.front() != L']' && s.front() != L'}')
        {
            res += s.front();
            s.remove_prefix(1);
        }
        if (res.empty())
            throw InvalidJson{};
        return res;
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
