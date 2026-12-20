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
        // Reads a complete array. Object members outside the item schema are checked and skipped.
        void loadSequenceFromStream(SequenceBase& sequence, std::wistream& stream) const;
        void saveSectionToStream(const Section& section, std::wostream& stream) const override;

    private:
        void saveNode(std::wostream& stream, const DomNodeBase& node, std::size_t indent = 0) const;
        static std::wstring escapeString(std::wstring_view sv);
    };
}
