module ClaFi.Dom.Formats.Xml;

import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.DomEngine;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::Dom::FileFormat
{
    namespace
    {
        struct InvalidXml {};

        // XML 1.0 uses the same character set for literal text and numeric references.
        [[nodiscard]] constexpr bool xmlCharacter(const char32_t value)
        {
            return value == U'\t' || value == U'\n' || value == U'\r'
                || (value >= 0x20 && value <= 0xD7FF)
                || (value >= 0xE000 && value <= 0xFFFD)
                || (value >= 0x10000 && value <= 0x10FFFF);
        }

        void checkCharacters(std::wstring_view text)
        {
            while (!text.empty())
            {
                const wchar_t first = text.front();
                if (first < 0xD800 && xmlCharacter(first))
                {
                    text.remove_prefix(1);
                    continue;
                }
                const WideCharacter ch = readWideCharacter(text);
                if (!xmlCharacter(ch.codePoint) || (ch.codePoint == 0xFFFD && first != L'\uFFFD'))
                    throw InvalidXml{};
                text.remove_prefix(ch.length);
            }
        }

        [[nodiscard]] char32_t readReference(std::wstring_view& text)
        {
            const bool hex = text.starts_with(L'x');
            if (hex)
                text.remove_prefix(1);
            const int base = hex ? 16 : 10;
            char32_t value = 0;
            while (!text.empty() && text.front() != L';')
            {
                const int digit = hexDigit(text.front());
                if (digit < 0 || digit >= base)
                    throw InvalidXml{};
                value = value * base + digit;
                if (value > 0x10FFFF)
                    throw InvalidXml{};
                text.remove_prefix(1);
            }
            if (text.empty() || !xmlCharacter(value))
                throw InvalidXml{};
            text.remove_prefix(1);
            return value;
        }
    }

    void Xml::writeHeader(std::wostream& stream) const
    {
        stream << L"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    }

    void Xml::loadSectionFromStream(Section& section, std::wistream& stream) const
    {
        const std::wstring content = readStream(stream);

        std::wstring_view view = content;
        skipWhitespace(view);

        // Skip an optional XML declaration: <?xml ... ?>
        // Not handled via readHeader(), same as ClaFi/Json: everything
        // about recognizing and discarding this prefix lives here, in the
        // one place that already reads and re-scans the whole stream.
        if (view.size() >= 2 && view[0] == L'<' && view[1] == L'?')
        {
            std::size_t end = view.find(L"?>");
            if (end != std::wstring_view::npos)
            {
                view.remove_prefix(end + 2);
            }
            skipWhitespace(view);
        }

        if (view.empty() || view.front() != L'<')
        {
            return;
        }

        try
        {
            checkCharacters(content);
            parseElement(view, &section);
        }
        catch (const InvalidXml&)
        {
            stream.setstate(std::ios::failbit);
        }
    }

    void Xml::saveSectionToStream(const Section& section, std::wostream& stream) const
    {
        try
        {
            saveNode(stream, L"Document", section, 0);
            stream << L"\n";
        }
        catch (const InvalidXml&)
        {
            stream.setstate(std::ios::failbit);
        }
    }

    // **Words a reader keeps to the character are written inline**: a section's unnamed value is
    // its element's text, and a multi-type sequence that has an unnamed blueprint holds its unnamed
    // items as text between the elements of the rest. Nothing is indented inside either, since a
    // reader takes every blank there as part of the words.
    void Xml::saveNode(std::wostream& stream, std::wstring_view tagName, const DomNodeBase& node,
        std::size_t indent, Placement placement) const
    {
        checkCharacters(tagName);
        const bool inlined = placement == Placement::Inline;
        const std::wstring pad = inlined ? std::wstring{} : std::wstring(indent * 2, L' ');
        const wchar_t* lineEnd = inlined ? L"" : L"\n";

        if (node.type() == DomNodeType::ScalarValue)
        {
            std::wstring raw = static_cast<const ScalarValueBase&>(node).getAsRaw();
            stream << pad << L"<" << tagName << L">" << escape(raw, false) << L"</" << tagName << L">" << lineEnd;
        }
        else if (isSectionLike(node.type()))
        {
            auto& sec = static_cast<const Section&>(node);
            auto keys = sec.getKeys();

            const DomNodeBase* textChild = sec.child(L"");
            const ScalarValueBase* text = textChild && textChild->type() == DomNodeType::ScalarValue
                ? static_cast<const ScalarValueBase*>(textChild)
                : nullptr;

            std::vector<std::wstring_view> scalarKeys;
            std::vector<std::wstring_view> compositeKeys;

            for (const auto& key : keys)
            {
                const DomNodeBase* child = sec.child(key);
                if (key.empty() && text)
                {
                    continue;
                }
                if (k_scalarsAsAttributes && child->type() == DomNodeType::ScalarValue)
                {
                    scalarKeys.push_back(key);
                }
                else
                {
                    compositeKeys.push_back(key);
                }
            }

            stream << pad << L"<" << tagName;
            for (const auto& key : scalarKeys)
            {
                std::wstring raw = static_cast<const ScalarValueBase&>(*sec.child(key)).getAsRaw();
                checkCharacters(key);
                stream << L" " << key << L"=\"" << escape(raw, true) << L"\"";
            }

            if (compositeKeys.empty() && !text)
            {
                stream << L"/>" << lineEnd;
                return;
            }

            if (text)
            {
                stream << L">" << escape(text->getAsRaw(), false);
                for (const auto& key : compositeKeys)
                {
                    saveNode(stream, key, *sec.child(key), 0, Placement::Inline);
                }
                stream << L"</" << tagName << L">" << lineEnd;
                return;
            }

            stream << L">" << lineEnd;
            for (const auto& key : compositeKeys)
            {
                saveNode(stream, key, *sec.child(key), indent + 1, placement);
            }
            stream << pad << L"</" << tagName << L">" << lineEnd;
        }
        else if (node.type() == DomNodeType::MultiTypeSequence)
        {
            const MultiTypeSequence& list = static_cast<const MultiTypeSequence&>(node);
            const bool holdsText = list.blueprint(L"") != nullptr;
            const bool itemsInlined = inlined || holdsText;
            const Placement itemPlacement = itemsInlined ? Placement::Inline : Placement::Indented;

            stream << pad << L"<" << tagName << L">" << (itemsInlined ? L"" : L"\n");
            for (const MultiTypeSequence::Item& item : list.items())
            {
                if (item.name.empty() && item.node->type() == DomNodeType::ScalarValue)
                {
                    stream << escape(static_cast<const ScalarValueBase&>(*item.node).getAsRaw(), false);
                    continue;
                }
                saveNode(stream, item.name, *item.node, indent + 1, itemPlacement);
            }
            stream << (itemsInlined ? L"" : pad) << L"</" << tagName << L">" << lineEnd;
        }
        else if (node.type() == DomNodeType::Sequence)
        {
            auto& seq = static_cast<const SequenceBase&>(node);

            stream << pad << L"<" << tagName << L">" << lineEnd;
            for (std::size_t i = 0; i < seq.size(); ++i)
            {
                saveNode(stream, L"Item", *seq.child(i), indent + 1, placement);
            }
            stream << pad << L"</" << tagName << L">" << lineEnd;
        }
    }

    std::wstring Xml::parseElementName(std::wstring_view& s)
    {
        skipWhitespace(s);
        match(s, L'<');
        return parseTagName(s);
    }

    void Xml::parseElement(std::wstring_view& s, DomNodeBase* target)
    {
        parseElementName(s); // consumed for syntax only — target is already known here
        parseElementBody(s, target);
    }

    // Parses an element's attributes, content, and closing tag into
    // `target`, given `s` positioned right after the name (the caller
    // already consumed "<Name" via parseElementName, either here or in a
    // parent's child loop). Attributes are parsed and applied one at a
    // time, directly — no intermediate collection. Tolerates target ==
    // nullptr throughout (an unrecognized key or a schema-mismatched
    // element): still fully consumes the element's tokens to stay in sync
    // with the stream, just doesn't store anything.
    void Xml::parseElementBody(std::wstring_view& s, DomNodeBase* target)
    {
        Section* sec = (target && isSectionLike(target->type()))
            ? static_cast<Section*>(target)
            : nullptr;

        skipWhitespace(s);
        while (!s.empty() && s.front() != L'/' && s.front() != L'>')
        {
            const std::wstring attrName = parseTagName(s);
            if (attrName.empty() || !match(s, L'=') || !match(s, L'"'))
                throw InvalidXml{};
            std::wstring attrValue = parseEscapedUntil(s, L'"');
            match(s, L'"');
            skipWhitespace(s);

            if (sec)
            {
                DomNodeBase* attrTarget = sec->child(attrName);
                if (attrTarget && attrTarget->type() == DomNodeType::ScalarValue)
                {
                    static_cast<ScalarValueBase*>(attrTarget)->setFromRaw(attrValue);
                }
                else if (!attrTarget)
                {
                    sec->emitSchemaError(*sec, L"Schema mismatch: Unknown XML attribute key.");
                }
            }
        }

        const bool selfClosing = match(s, L'/');
        match(s, L'>');

        // A multi-type sequence, and a section with an unnamed value, are read to the character.
        MultiTypeSequence* list = target && target->type() == DomNodeType::MultiTypeSequence
            ? static_cast<MultiTypeSequence*>(target)
            : nullptr;
        DomNodeBase* unnamed = sec ? sec->child(L"") : nullptr;
        ScalarValueBase* unnamedValue = unnamed && unnamed->type() == DomNodeType::ScalarValue
            ? static_cast<ScalarValueBase*>(unnamed)
            : nullptr;
        if (!selfClosing && !list && !unnamedValue && (!target || target->type() != DomNodeType::ScalarValue))
            skipWhitespace(s);

        if (selfClosing || s.starts_with(L"</"))
        {
            if (unnamedValue)
                unnamedValue->setFromRaw(L"");
            else if (list)
                list->clear();
            else if (target && target->type() == DomNodeType::ScalarValue)
                static_cast<ScalarValueBase*>(target)->setFromRaw(L"");
            else if (target && target->type() == DomNodeType::Sequence)
                static_cast<SequenceBase*>(target)->clear();
            if (selfClosing)
                return;
        }
        else if (list || unnamedValue)
            parseWordsAndElements(s, target, sec, list, unnamedValue);
        else if (s.starts_with(L'<'))
        {
            // Nested child elements: target should be a Section/CompositeValue
            // (children looked up by tag name) or a Sequence (tag name
            // ignored, always appends a fresh item). `sec` was already
            // resolved above, alongside the attribute pass.
            SequenceBase* seq = nullptr;

            if (target)
            {
                if (target->type() == DomNodeType::Sequence)
                {
                    seq = static_cast<SequenceBase*>(target);
                    seq->clear();
                }
                else if (!sec)
                {
                    target->emitSchemaError(*target, L"Schema mismatch: XML expected a scalar value, nested elements found.");
                }
            }

            while (!s.empty() && !(s.front() == L'<' && s.size() >= 2 && s[1] == L'/'))
            {
                // Parse just the child's name — enough to resolve its
                // target — then continue parsing its attributes/content
                // via parseElementBody, starting from right after the name.
                std::wstring childName = parseElementName(s);
                DomNodeBase* childTarget = nullptr;

                if (sec)
                {
                    childTarget = sec->child(childName);
                    if (!childTarget)
                    {
                        sec->emitSchemaError(*sec, L"Schema mismatch: Unknown XML element key.");
                    }
                }
                else if (seq)
                {
                    childTarget = &seq->addNode();
                }

                parseElementBody(s, childTarget);
                skipWhitespace(s);
            }
        }
        else
        {
            // Plain text content.
            std::wstring text = parseEscapedUntil(s, L'<');
            if (target)
            {
                if (target->type() == DomNodeType::ScalarValue)
                {
                    static_cast<ScalarValueBase*>(target)->setFromRaw(text);
                }
                else
                {
                    target->emitSchemaError(*target, L"Schema mismatch: XML expected a composite or sequence, text found.");
                }
            }
        }

        // Consume the closing tag: </TagName>
        skipWhitespace(s);
        match(s, L'<');
        match(s, L'/');
        parseTagName(s);
        skipWhitespace(s);
        match(s, L'>');
    }

    // **Words and elements in the order written, nothing skipped.** A run of words is the
    // section's unnamed value, or an unnamed item of the list where its blueprints have one; a run
    // of blanks anywhere else is only layout.
    void Xml::parseWordsAndElements(std::wstring_view& s, DomNodeBase* target, Section* sec,
        MultiTypeSequence* list, ScalarValueBase* text)
    {
        if (list)
        {
            list->clear();
        }
        const DomNodeBase* unnamedBlueprint = list ? list->blueprint(L"") : nullptr;
        const bool listTakesWords = unnamedBlueprint
            && unnamedBlueprint->type() == DomNodeType::ScalarValue;

        std::wstring words = std::wstring{};
        while (!s.empty() && !(s.front() == L'<' && s.size() >= 2 && s[1] == L'/'))
        {
            if (s.front() != L'<')
            {
                std::wstring run = parseEscapedUntil(s, L'<');
                if (text)
                {
                    words += run;
                }
                else if (listTakesWords)
                {
                    static_cast<ScalarValueBase*>(list->add(L""))->setFromRaw(run);
                }
                else if (!std::ranges::all_of(run, [](wchar_t c){
                    return std::iswspace(c) != 0;
                }))
                {
                    target->emitSchemaError(*target, L"Schema mismatch: XML words found where no unnamed value is.");
                }
                continue;
            }

            std::wstring childName = parseElementName(s);
            DomNodeBase* childTarget = nullptr;
            if (list)
            {
                if (list->blueprint(childName))
                {
                    childTarget = list->add(childName);
                }
                else
                {
                    list->emitSchemaError(*list, L"Schema mismatch: No blueprint for the item's name.");
                }
            }
            else if (sec)
            {
                childTarget = sec->child(childName);
                if (!childTarget)
                {
                    sec->emitSchemaError(*sec, L"Schema mismatch: Unknown XML element key.");
                }
            }
            parseElementBody(s, childTarget);
        }

        if (text)
        {
            text->setFromRaw(words);
        }
    }

    bool Xml::matchLiteral(std::wstring_view& s, std::wstring_view literal)
    {
        if (s.size() >= literal.size() && s.substr(0, literal.size()) == literal)
        {
            s.remove_prefix(literal.size());
            return true;
        }
        return false;
    }

    std::wstring Xml::parseTagName(std::wstring_view& s)
    {
        std::wstring name = std::wstring{};
        while (!s.empty() && (std::iswalnum(s.front()) || s.front() == L'_' || s.front() == L'-' || s.front() == L'.'))
        {
            name += s.front();
            s.remove_prefix(1);
        }
        return name;
    }

    std::wstring Xml::parseEscapedUntil(std::wstring_view& s, wchar_t terminator)
    {
        std::wstring result;
        while (!s.empty() && s.front() != terminator)
        {
            if (s.front() == L'&')
            {
                if (matchLiteral(s, L"&#"))
                    appendCodePoint(result, readReference(s));
                else if (matchLiteral(s, L"&amp;"))
                    result += L'&';
                else if (matchLiteral(s, L"&lt;"))
                    result += L'<';
                else if (matchLiteral(s, L"&gt;"))
                    result += L'>';
                else if (matchLiteral(s, L"&quot;"))
                    result += L'"';
                else if (matchLiteral(s, L"&apos;"))
                    result += L'\'';
                else
                    throw InvalidXml{};
                continue;
            }

            // Only literal whitespace is normalized. A reference supplies its character unchanged.
            wchar_t ch = s.front();
            s.remove_prefix(1);
            if (ch == L'\r')
            {
                if (s.starts_with(L'\n'))
                    s.remove_prefix(1);
                ch = L'\n';
            }
            if (terminator == L'"' && (ch == L'\t' || ch == L'\n'))
                ch = L' ';
            result += ch;
        }
        if (s.empty())
            throw InvalidXml{};
        return result;
    }

    std::wstring Xml::escape(const std::wstring_view text, const bool attribute)
    {
        checkCharacters(text);
        std::wstring result;
        for (const wchar_t ch : text)
        {
            if (ch == L'&')
                result += L"&amp;";
            else if (ch == L'<')
                result += L"&lt;";
            else if (ch == L'>' && !attribute)
                result += L"&gt;";
            else if (ch == L'"' && attribute)
                result += L"&quot;";
            else if (ch == L'\t' && attribute)
                result += L"&#x9;";
            else if (ch == L'\n' && attribute)
                result += L"&#xA;";
            else if (ch == L'\r')
                result += L"&#xD;";
            else
                result += ch;
        }
        return result;
    }
}
