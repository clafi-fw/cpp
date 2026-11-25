module ClaFi.Core.DomEngine_Document;

import ClaFi.Core.DomEngine;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::Dom
{
    bool FileFormatBase::saveSectionToFile(const Section& section,
        const std::filesystem::path& path) const
    {
        try
        {
            saveSectionToFileOrThrow(section, path);
            return true;
        }
        catch (const std::ios_base::failure&)
        {
            return false;
        }
    }

    void FileFormatBase::saveSectionToFileOrThrow(const Section& section,
        const std::filesystem::path& path) const
    {
        const std::filesystem::path directory = path.parent_path();
        if (!directory.empty() && !std::filesystem::exists(directory))
            std::filesystem::create_directories(directory);

        std::wostringstream text;
        text.exceptions(std::ios::badbit | std::ios::failbit);
        writeHeader(text);
        saveSectionToStream(section, text);
        const std::string utf8 = toUtf8(text.view());

        // Text mode preserves the platform's line endings after encoding the document as UTF-8.
        writeFileBytesOrThrow(path, utf8, std::ios::out);
    }

    bool FileFormatBase::loadSectionFromFile(Section& section, const std::filesystem::path& path) const
    {
        std::error_code error;
        return loadSectionFromFile(section, path, error);
    }

    bool FileFormatBase::loadSectionFromFile(Section& section, const std::filesystem::path& path,
        std::error_code& error) const
    {
        std::string utf8;
        error = readFileBytes(path, utf8);
        if (error)
            return false;

        // A file written by another editor may carry a byte order mark. It states the encoding
        // this reader already knows, so it is dropped rather than read as a character - it
        // would otherwise arrive as a zero-width space at the head of the first key.
        constexpr std::string_view k_utf8Bom = "\xEF\xBB\xBF";
        std::string_view body = utf8;
        if (body.starts_with(k_utf8Bom))
        {
            body.remove_prefix(k_utf8Bom.size());
        }

        // **A file written on Windows ends its lines with CR LF.** A text stream drops the CR there
        // and keeps it everywhere else, where it would end every value read; the reader's line
        // end is LF alone, on every platform.
        std::string lines;
        lines.reserve(body.size());
        for (std::size_t i = 0; i < body.size(); ++i)
        {
            const bool lineEnd = body[i] == '\r' && i + 1 < body.size() && body[i + 1] == '\n';
            if (!lineEnd)
                lines.push_back(body[i]);
        }

        std::wstringstream text{ fromUtf8(lines) };
        readHeader(text);
        {
            auto transaction = section.startTransaction();
            loadSectionFromStream(section, text);
        }
        return true;
    }
}
