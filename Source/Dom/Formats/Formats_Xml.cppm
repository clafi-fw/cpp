// =========================================================================
// ClaFi.Dom.Formats.Xml
// =========================================================================
//
// Not a general-purpose XML 1.0 parser — implements enough of XML to
// round-trip **this** engine's own schema-driven DOM. Known deviations:
//
// - No CDATA sections, XML comments ("<!-- -->"), DOCTYPE/DTD, namespaces,
//   or processing instructions other than the leading "<?xml ... ?>"
//   declaration (which is skipped unconditionally, not validated).
// - Only double-quoted attribute values ("attr=\"value\"") are supported.
//   XML permits either double or single quotes for the same purpose;
//   single-quoted attributes ('attr=\'value\'') aren't recognized.
// - Mixed content only where words are kept: a multi-type sequence's element
//   holds its unnamed items as text between the elements of the rest, and a
//   section's unnamed value is its element's text. Every other body is
//   either pure text or pure nested elements.
// - Schema-bound, not schema-inferring: every element/attribute name is
//   resolved against the pre-existing DOM schema via Section::child(). It
//   cannot represent an arbitrary XML document with no corresponding
//   schema; an unrecognized key emits a SchemaErrorEvent and is discarded
//   rather than preserved.
export module ClaFi.Dom.Formats.Xml;

import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.DomEngine;
import ClaFi.StdLib;

namespace ClaFi::Dom::FileFormat
{
    export class Xml : public FileFormatBase
    {
    public:
        void writeHeader(std::wostream& stream) const override;
        void loadSectionFromStream(Section& section, std::wistream& stream) const override;
        void saveSectionToStream(const Section& section, std::wostream& stream) const override;

    private:
        // Whether an element is written on lines of its own or inside words, with no blank added.
        enum class Placement
        {
            Indented,
            Inline
        };

    private:
        void saveNode(std::wostream& stream, std::wstring_view tagName, const DomNodeBase& node,
            std::size_t indent, Placement placement = Placement::Indented) const;

        static std::wstring parseElementName(std::wstring_view& s);
        static void parseChild(std::wstring_view& s, Section* section, SequenceBase* sequence,
            MultiTypeSequence* list);
        static void parseElementBody(std::wstring_view& s, std::wstring_view name, DomNodeBase* target);
        static void parseWordsAndElements(std::wstring_view& s, DomNodeBase* target, Section* sec,
            MultiTypeSequence* list, ScalarValueBase* text);

        static bool matchLiteral(std::wstring_view& s, std::wstring_view literal);
        static std::wstring parseTagName(std::wstring_view& s);
        static std::wstring parseEscapedUntil(std::wstring_view& s, wchar_t terminator);
        static std::wstring escape(std::wstring_view text, bool attribute);

    private:
        // Flip this to switch how scalars are written. When true, a
        // Section's scalar children are written as attributes on its own
        // opening tag instead of as separate child elements; a Section
        // with no remaining non-scalar children is self-closed. Reading
        // is unaffected by this flag either way — attributes are always
        // recognized on read, regardless of which mode wrote the file.
        static constexpr bool k_scalarsAsAttributes = true;
    };
}
