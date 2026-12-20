// =========================================================================
// ClaFi.Dom.Formats.Json
// =========================================================================
//
// Not a general-purpose RFC 8259 parser — implements enough of JSON to
// round-trip **this** engine's own schema-driven DOM. Known deviations:
//
// - The root value must be a JSON object ("{...}"); loadSectionFromStream
//   returns immediately if the document doesn't start with '{'. A bare
//   top-level array or scalar, which RFC 8259 permits, isn't accepted.
// - Whitespace and number scanning are more permissive than the spec:
//   skipWhitespace accepts any std::iswspace character (RFC 8259 only defines
//   space/tab/LF/CR as insignificant whitespace), and number tokens
//   aren't validated against the grammar (leading zeros, a lone
//   fractional part with no integer digit, etc. are all accepted rather
//   than rejected).
// - Schema-bound, not schema-inferring: every object key is resolved
//   against the pre-existing DOM schema via Section::child(). It cannot
//   represent an arbitrary JSON document with no corresponding schema; an
//   unrecognized key emits a SchemaErrorEvent and is discarded rather
//   than preserved.
export module ClaFi.Dom.Formats.Json;

import ClaFi.Core.DomEngine_Document;
import ClaFi.Core.DomEngine;
import ClaFi.StdLib;

namespace ClaFi::Dom::FileFormat
{
    export class Json : public FileFormatBase
    {
    public:
        void loadSectionFromStream(Section& section, std::wistream& stream) const override;
        void saveSectionToStream(const Section& section, std::wostream& stream) const override;

    private:
        void saveNode(std::wostream& stream, const DomNodeBase& node, std::size_t indent = 0) const;
        static void parseValue(std::wstring_view& s, DomNodeBase* target);

        static std::wstring parseString(std::wstring_view& s);
        static std::wstring parsePrimitive(std::wstring_view& s);
        static std::wstring escapeString(std::wstring_view sv);
    };
}
